#include "render/screen.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "scene/canvas.h"

#ifdef __vita__
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <vitaGL.h>
#include <vitashark.h>
#else
#include <GLES2/gl2.h>
#include <GLES2/gl2ext.h>
#endif

namespace t4r {

void say(const char* format, ...); // the port's log

namespace {
// The programs are written once, in Cg's words, which OpenGL's language is given by names.
#ifdef __vita__
constexpr const char* kWords = "#define flat_tex(s, p) tex2D(s, p)\n#define over_q(s, p) tex2Dproj(s, p)\n";
#else
constexpr const char* kWords = R"(#define float2 vec2
#define float3 vec3
#define float4 vec4
#define half4 vec4
#define half3 vec3
#define half float
#define lerp mix
#define flat_tex(s, p) texture2D(s, p)
#define over_q(s, p) texture2DProj(s, p)
)";
#endif

struct Name {
    const char *type, *name, *place;
};
// main() of either language, around the same body. What comes in and goes out is called by its name in it.
std::string program_text(bool fragment, std::initializer_list<Name> in, std::initializer_list<Name> out, std::initializer_list<Name> fixed, const std::string& body) {
#ifdef __vita__
    std::string t = kWords;
    t += "void main(\n";
    for (const Name& n : in)
        t += std::string("  ") + (fragment ? "in " : "") + n.type + " " + n.name + (fragment ? std::string(" : ") + n.place : "") + ",\n";
    for (const Name& n : fixed)
        t += std::string("  uniform ") + n.type + " " + n.name + ",\n";
    for (const Name& n : out)
        t += std::string("  out ") + n.type + " " + n.name + " : " + n.place + ",\n";
    t += fragment ? "  out half4 o_colour : COLOR)\n" : "  out float4 o_place : POSITION)\n";
    return t + "{\n" + body + "}\n";
#else
    std::string t = fragment ? "precision highp float;\n" : "";
    t += kWords;
    for (const Name& n : in)
        t += std::string(fragment ? "varying " : "attribute ") + n.type + " " + n.name + ";\n";
    for (const Name& n : out)
        t += std::string("varying ") + n.type + " " + n.name + ";\n";
    for (const Name& n : fixed)
        t += std::string("uniform ") + n.type + " " + n.name + ";\n";
    t += fragment ? "#define o_colour gl_FragColor\n" : "#define o_place gl_Position\n";
    return t + "void main() {\n" + body + "}\n";
#endif
}

unsigned gl_factor(Draw::Factor f) {
    switch (f) {
    case Draw::kZero: return GL_ZERO;
    case Draw::kOne: return GL_ONE;
    case Draw::kSrcAlpha: return GL_SRC_ALPHA;
    case Draw::kLessSrcAlpha: return GL_ONE_MINUS_SRC_ALPHA;
    case Draw::kDstAlpha: return GL_DST_ALPHA;
    case Draw::kLessDstAlpha: return GL_ONE_MINUS_DST_ALPHA;
    default: return GL_DST_COLOR;
    }
}
u32 program_key(const Draw& d) {
    return u32(d.kind) | u32(d.tfx) << 2 | u32(d.own_alpha) << 4 | u32(d.fog) << 5 | u32(d.test) << 6 | u32(d.half) << 9 | u32(d.fixed_alpha) << 10 | u32(d.lift) << 11 | u32(d.blend) << 12;
}
} // namespace

unsigned Screen::compile(bool fragment, const std::string& text, std::string& err) {
    const unsigned s = glCreateShader(fragment ? GL_FRAGMENT_SHADER : GL_VERTEX_SHADER);
#ifdef __vita__
    // Compiled on the console by Sony's compiler, once: what it makes is kept by the text's own sum.
    u64 sum = 0xCBF29CE484222325ull;
    for (const char c : text)
        sum = (sum ^ u8(c)) * 0x100000001B3ull;
    char name[40];
    std::snprintf(name, sizeof name, "/%016llx.gxp", (unsigned long long)sum);
    std::vector<u8> code;
    if (std::FILE* f = programs_.empty() ? nullptr : std::fopen((programs_ + name).c_str(), "rb")) {
        std::fseek(f, 0, SEEK_END);
        code.resize(size_t(std::max(0l, std::ftell(f))));
        std::rewind(f);
        if (std::fread(code.data(), 1, code.size(), f) != code.size())
            code.clear();
        std::fclose(f);
    }
    if (code.size() < 4 || std::memcmp(code.data(), "GXP", 4) != 0) {
        uint32_t size = u32(text.size());
        const SceGxmProgram* made = shark_compile_shader_extended(text.c_str(), &size, fragment ? SHARK_FRAGMENT_SHADER : SHARK_VERTEX_SHADER, SHARK_OPT_FAST, 1, 0, 1);
        if (!made) {
            err = "a program does not compile (is libshacccg.suprx in ur0:data?)";
            say("%s:\n%s", err.c_str(), text.c_str());
            shark_clear_output();
            return 0;
        }
        const u8* from = reinterpret_cast<const u8*>(made);
        code.assign(from, from + size);
        shark_clear_output();
        if (std::FILE* f = programs_.empty() ? nullptr : std::fopen((programs_ + name).c_str(), "wb")) {
            const bool whole = std::fwrite(code.data(), 1, code.size(), f) == code.size();
            if (std::fclose(f) != 0 || !whole)
                std::remove((programs_ + name).c_str());
        }
    }
    vglShaderGxpBinary(1, &s, code.data(), int(code.size()));
#else
    const char* const at = text.c_str();
    glShaderSource(s, 1, &at, nullptr);
    glCompileShader(s);
    int ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char why[2048] = "";
        glGetShaderInfoLog(s, sizeof why, nullptr, why);
        err = std::string(why) + "\n" + text;
        return 0;
    }
#endif
    return s;
}

unsigned Screen::link(const std::string& vertex, const std::string& fragment, const char* const* names, std::string& err) {
    const unsigned v = compile(false, vertex, err), f = v ? compile(true, fragment, err) : 0;
    if (!v || !f)
        return 0;
    const unsigned p = glCreateProgram();
    glAttachShader(p, v), glAttachShader(p, f);
    for (unsigned k = 0; names[k]; k++)
        glBindAttribLocation(p, k, names[k]);
    glLinkProgram(p);
    int ok = 0;
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok)
        err = "a program does not link";
    stats.programs++;
    return ok ? p : 0;
}

// The GS's pixel up to the blend, for one way of drawing. Colours are 0 to 1; alphas are one at the GS's 128.
const Screen::Program& Screen::program(const Draw& d) {
    const auto [at, first] = made_.try_emplace(program_key(d));
    Program& p = at->second;
    if (!first)
        return p;
    const bool tex = d.kind != Draw::kPlain, sheet = d.kind == Draw::kSheet;
    std::string v = "  o_place = float4(at.x * size.x - 1.0, at.y * size.y - 1.0, at.z * 2.0 - 1.0, 1.0);\n  colour = rgba * tint;\n";
    if (sheet)
        v += "  uv = st;\n  edge = limit;\n";
    else if (tex)
        v += "  uv = stq;\n";
    if (d.fog)
        v += "  far = misc.x;\n";
    std::string f;
    if (tex) {
        f += sheet ? "  half4 t = flat_tex(picture, clamp(uv, edge.xy, edge.zw));\n" : "  half4 t = over_q(picture, uv);\n";
        if (d.half)
            f += "  t.a = t.a > 0.5 ? alphas.y : alphas.x;\n";
        if (d.tfx == 0)
            f += d.own_alpha ? "  half4 c = t * colour;\n" : "  half4 c = half4(t.rgb * colour.rgb, colour.a);\n";
        else if (d.tfx == 1)
            f += d.own_alpha ? "  half4 c = t;\n" : "  half4 c = half4(t.rgb, colour.a);\n";
        else
            f += std::string("  half4 c = half4(t.rgb * colour.rgb + colour.a * 0.50196, ") + (!d.own_alpha ? "colour.a" : d.tfx == 2 ? "t.a + colour.a" : "t.a") + ");\n";
    } else {
        f += "  half4 c = colour;\n";
    }
    if (d.test != 1) { // more.x: what to compare with
        static constexpr const char* kFails[8] = {"true", "false", "c.a >= more.x - 0.00196", "c.a > more.x + 0.00196", "abs(c.a - more.x) > 0.00391", "c.a < more.x - 0.00391", "c.a <= more.x + 0.00196", "abs(c.a - more.x) <= 0.00391"};
        f += std::string("  if (") + kFails[d.test & 7] + ") discard;\n";
    }
    if (d.fog)
        f += "  c.rgb = lerp(half3(fog), half3(clamp(c.rgb, 0.0, 1.0)), half(far));\n";
    if (d.lift)
        f += "  c.rgb = half3(1.0, 1.0, 1.0) * max(times.x + times.y * c.a, 0.0);\n";
    else if (d.blend)
        f += "  c.rgb = clamp(c.rgb, 0.0, 1.0) * (times.x + times.y * c.a);\n";
    if (d.fixed_alpha)
        f += "  c.a = more.y;\n";
    f += "  o_colour = c;\n";

    std::vector<Name> in = {{"float3", "at", ""}, {"float4", "rgba", ""}}, across = {{"float4", "colour", "TEXCOORD0"}};
    const char* names[5] = {"at", "rgba"};
    int n = 2;
    if (sheet) {
        in.push_back({"float2", "st", ""}), in.push_back({"float4", "limit", ""});
        names[n++] = "st", names[n++] = "limit";
        across.push_back({"float2", "uv", "TEXCOORD1"}), across.push_back({"float4", "edge", "TEXCOORD2"});
    } else {
        if (tex)
            in.push_back({"float3", "stq", ""}), names[n++] = "stq", across.push_back({"float3", "uv", "TEXCOORD1"});
        if (d.fog)
            in.push_back({"float4", "misc", ""}), names[n++] = "misc", across.push_back({"float", "far", "TEXCOORD2"});
    }
    names[n] = nullptr;
    std::vector<Name> fixed;
    if (tex)
        fixed.push_back({"sampler2D", "picture", ""});
    if (d.half)
        fixed.push_back({"float2", "alphas", ""});
    if (d.test != 1 || d.fixed_alpha)
        fixed.push_back({"float2", "more", ""});
    if (d.blend || d.lift)
        fixed.push_back({"float2", "times", ""});
    if (d.fog)
        fixed.push_back({"float3", "fog", ""});
    const auto list = [](const std::vector<Name>& l, auto use) {
        switch (l.size()) {
        case 0: return use({});
        case 1: return use({l[0]});
        case 2: return use({l[0], l[1]});
        case 3: return use({l[0], l[1], l[2]});
        case 4: return use({l[0], l[1], l[2], l[3]});
        default: return use({l[0], l[1], l[2], l[3], l[4]});
        }
    };
    using List = std::initializer_list<Name>;
    const std::string vt = list(in, [&](List i) { return list(across, [&](List a) { return program_text(false, i, a, {{"float2", "size", ""}, {"float4", "tint", ""}}, v); }); });
    const std::string ft = list(across, [&](List a) { return list(fixed, [&](List x) { return program_text(true, a, {}, x, f); }); });
    std::string err;
    p.id = link(vt, ft, names, err);
    if (!p.id) {
        say("picture: %s", err.c_str());
        return p;
    }
    glUseProgram(p.id);
    p.size = glGetUniformLocation(p.id, "size"), p.tint = glGetUniformLocation(p.id, "tint");
    p.times = glGetUniformLocation(p.id, "times"), p.more = glGetUniformLocation(p.id, "more");
    p.fog = glGetUniformLocation(p.id, "fog"), p.alphas = glGetUniformLocation(p.id, "alphas");
    p.picture = glGetUniformLocation(p.id, "picture");
    if (p.picture >= 0)
        glUniform1i(p.picture, 0);
    // The colour's scale: times 255 / 128 where it multiplies a texture; its alpha always.
    const float scale = tex && d.tfx != 1 ? 255.0f / 128 : 1;
    glUniform4f(p.tint, scale, scale, scale, 255.0f / 128);
    return p;
}

bool Screen::open(const std::string& programs, std::string& err) {
    programs_ = programs;
    const std::string v = program_text(false, {{"float2", "at", ""}, {"float2", "st", ""}}, {{"float2", "uv", "TEXCOORD0"}}, {}, "  o_place = float4(at, 0.5, 1.0);\n  uv = st;\n");
    const std::string f = program_text(true, {{"float2", "uv", "TEXCOORD0"}}, {}, {{"sampler2D", "picture", ""}, {"float4", "fade", ""}}, "  o_colour = half4(lerp(half3(flat_tex(picture, uv).rgb), half3(fade.rgb), half(fade.a)), 1.0);\n");
    const char* const names[] = {"at", "st", nullptr};
    show_.id = link(v, f, names, err);
    if (!show_.id)
        return false;
    glUseProgram(show_.id);
    show_.fog = glGetUniformLocation(show_.id, "fade"), show_.picture = glGetUniformLocation(show_.id, "picture");
    glUniform1i(show_.picture, 0);
    glGenBuffers(1, &corners_), glGenBuffers(1, &quad_), glGenTextures(1, &plain_);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glDisable(GL_CULL_FACE);
    return true;
}

bool Screen::room(Frame* frames, int n, u32 corners) {
    for (int k = 0; k < n; k++) {
        const size_t bytes = size_t(corners) * sizeof(Corner);
#ifdef __vita__
        frames[k].corners = static_cast<Corner*>(vglAlloc(u32(bytes), VGL_MEM_RAM));
#else
        frames[k].corners = static_cast<Corner*>(::operator new(bytes));
#endif
        if (!frames[k].corners)
            return false;
        frames[k].room = corners;
    }
    return true;
}

void Screen::drop(Target& t) {
    if (t.fbo)
        glDeleteFramebuffers(1, &t.fbo);
    if (t.tex)
        glDeleteTextures(1, &t.tex);
    if (t.depth)
        glDeleteRenderbuffers(1, &t.depth);
    t = {};
}

void Screen::make(Target& t, const TargetSize& want) {
    drop(t);
    t.key = want.key, t.w = want.w, t.h = want.h;
    glGenTextures(1, &t.tex);
    glBindTexture(GL_TEXTURE_2D, t.tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, t.w, t.h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR), glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE), glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glGenFramebuffers(1, &t.fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, t.fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t.tex, 0);
    if (want.depth) {
        glGenRenderbuffers(1, &t.depth);
        glBindRenderbuffer(GL_RENDERBUFFER, t.depth);
#ifdef __vita__
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT32F, t.w, t.h);
#else
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24_OES, t.w, t.h);
#endif
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, t.depth);
    }
    if (const unsigned is = glCheckFramebufferStatus(GL_FRAMEBUFFER); is != GL_FRAMEBUFFER_COMPLETE)
        say("picture: target %X of %dx%d is not whole (%X)", t.key, t.w, t.h, is);
    t.fresh = true;
}

void Screen::targets(const Frame& f) {
    for (size_t k = f.targets.size(); k < targets_.size(); k++)
        drop(targets_[k]);
    targets_.resize(f.targets.size());
    for (size_t k = 0; k < targets_.size(); k++) {
        const TargetSize& want = f.targets[k];
        Target& t = targets_[k];
        if (t.key != want.key || t.w != want.w || t.h != want.h || !t.fbo || (want.depth && !t.depth))
            make(t, want);
        t.fresh |= want.wipe;
    }
}

// A texture's colours: its alphas so that the GS's 128 is one.
void Screen::textures(const Frame& f) {
    for (const u16 s : f.dropped)
        if (s < textures_.size() && textures_[s].id)
            glDeleteTextures(1, &textures_[s].id), textures_[s] = {};
    for (const NewTexture& n : f.made) {
        if (n.slot >= textures_.size())
            textures_.resize(size_t(n.slot) + 64);
        Texture& t = textures_[n.slot];
        t = {0, true, 3};
        const gs::Texture& from = *n.tex;
        const auto kept = [](u32 c) {
            const u32 a = c >> 24;
            return (c & 0xFFFFFF) | (a >= 128 ? 255u : (a * 255 + 64) >> 7) << 24;
        };
        u32 pal[256];
        if (n.pal)
            for (u32 i = 0; i < 256; i++)
                pal[i] = kept((*n.pal)[i]);
        int w = from.w, h = from.h;
        texels_.resize(size_t(w) * size_t(h));
        const size_t all = texels_.size();
        if (!from.idx.empty() && n.pal)
            for (size_t i = 0; i < all; i++)
                texels_[i] = pal[from.idx[i]];
        else
            for (size_t i = 0; i < all; i++)
                texels_[i] = kept(from.rgba[i]);
        if (n.half) { // the mean of four
            const int hw = w / 2, hh = h / 2;
            for (int y = 0; y < hh; y++)
                for (int x = 0; x < hw; x++) {
                    const u32* p = &texels_[size_t(y * 2) * size_t(w) + size_t(x * 2)];
                    const u32 c[4] = {p[0], p[1], p[w], p[w + 1]};
                    u32 even = 0x00020002, odd = 0x00020002;
                    for (const u32 v : c)
                        even += v & 0xFF00FF, odd += v >> 8 & 0xFF00FF;
                    texels_[size_t(y) * size_t(hw) + size_t(x)] = (even >> 2 & 0xFF00FF) | (odd >> 2 & 0xFF00FF) << 8;
                }
            w = hw, h = hh;
        }
        glGenTextures(1, &t.id);
        glBindTexture(GL_TEXTURE_2D, t.id);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, texels_.data());
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR), glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT), glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    }
}

void Screen::bind(const Target& t) {
    glBindFramebuffer(GL_FRAMEBUFFER, t.fbo);
    glViewport(0, 0, t.w, t.h);
    stats.scenes++;
}

void Screen::quad(unsigned tex, bool linear, float x, float y, float w, float h, float u, float v, const float* fade) {
    const float c[4][4] = {{x, y, 0, v < 0 ? -v : 0}, {x + w, y, u, v < 0 ? -v : 0}, {x, y + h, 0, v < 0 ? 0 : v}, {x + w, y + h, u, v < 0 ? 0 : v}};
    glUseProgram(show_.id);
    glUniform4fv(show_.fog, 1, fade);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, linear ? GL_LINEAR : GL_NEAREST), glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, linear ? GL_LINEAR : GL_NEAREST);
    glDisable(GL_BLEND), glDisable(GL_DEPTH_TEST), glDisable(GL_SCISSOR_TEST);
    glDepthMask(GL_FALSE);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glBindBuffer(GL_ARRAY_BUFFER, quad_);
    glBufferData(GL_ARRAY_BUFFER, sizeof c, c, GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(0), glEnableVertexAttribArray(1), glDisableVertexAttribArray(2), glDisableVertexAttribArray(3);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 16, nullptr);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 16, reinterpret_cast<const void*>(uintptr_t(8)));
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}

// To the screen, with black where the picture isn't. The targets' first row is their lowest in OpenGL's eyes: turned over here.
void Screen::show(unsigned tex, float shape, bool cut, const float* fade) {
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, kWidth, kHeight);
    glDisable(GL_SCISSOR_TEST);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    constexpr float kShape = float(kWidth) / kHeight;
    float w = 1, h = 1;
    if (shape > 0 && cut)
        h = kShape / shape;
    else if (shape > 0 && shape < kShape * 0.995f)
        w = shape / kShape;
    quad(tex, true, -w, -h, 2 * w, 2 * h, 1, -1, fade);
    stats.scenes++;
}

void Screen::draw(const Frame& f) {
    stats = {};
    targets(f);
    textures(f);
    stats.corners = f.used, stats.tests = 0;
    glActiveTexture(GL_TEXTURE0);
    glBindBuffer(GL_ARRAY_BUFFER, corners_);
#ifdef __vita__
    vglBufferData(GL_ARRAY_BUFFER, f.corners);
#else
    glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(f.used * sizeof(Corner)), f.corners, GL_DYNAMIC_DRAW);
#endif
    const Draw* was = nullptr;
    const Program* on = nullptr;
    unsigned bound = 0;
    int layout = -1;
    u32 failed = 0;
    for (const Draw& d : f.draws) {
        Target& t = targets_[d.target];
        unsigned tex = 0;
        if (d.copy) { // the target as it is now
            if (!copy_.fbo || copy_.w != t.w || copy_.h != t.h)
                make(copy_, {~0u, t.w, t.h, false, false});
            bind(copy_);
            static constexpr float kNone[4] = {};
            quad(t.tex, false, -1, -1, 2, 2, 1, 1, kNone);
            was = nullptr;
            tex = copy_.tex;
        }
        if (!was || was->target != d.target) {
            bind(t);
            if (t.fresh) {
                glDisable(GL_SCISSOR_TEST);
                glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
                glDepthMask(GL_TRUE);
                glClearColor(0, 0, 0, t.key >= Canvas::kScreen ? 1.0f : 0.0f);
#ifdef __vita__
                glClearDepthf(0);
#else
                glClearDepthf(0);
#endif
                glClear(GL_COLOR_BUFFER_BIT | (t.depth ? GL_DEPTH_BUFFER_BIT : 0));
                t.fresh = false;
            }
            was = nullptr;
        }
        const u32 key = program_key(d);
        if (!was || program_key(*was) != key) {
            if (skip_tests && d.test != 1) {
                Draw whole = d;
                whole.test = 1;
                on = &program(whole);
            } else {
                on = &program(d);
            }
            if (on->id)
                glUseProgram(on->id);
            was = nullptr; // its own numbers
        }
        if (!on->id) {
            failed++;
            continue;
        }
        if (!was) {
            glUniform2f(on->size, 2.0f / float(t.w), 2.0f / float(t.h));
            glEnable(GL_SCISSOR_TEST);
            layout = -1;
        }
        const int want = d.kind == Draw::kSheet ? 2 : (d.kind != Draw::kPlain ? 1 : 0) | (d.fog ? 4 : 0);
        if (layout != want) {
            layout = want;
            glBindBuffer(GL_ARRAY_BUFFER, corners_);
            const auto at = [](uintptr_t n) { return reinterpret_cast<const void*>(n); };
            glEnableVertexAttribArray(0), glEnableVertexAttribArray(1);
            glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 32, at(0));
            glVertexAttribPointer(1, 4, GL_UNSIGNED_BYTE, GL_TRUE, 32, at(12));
            unsigned n = 2;
            if (d.kind == Draw::kSheet) {
                glEnableVertexAttribArray(2), glEnableVertexAttribArray(3);
                glVertexAttribPointer(n++, 2, GL_FLOAT, GL_FALSE, 32, at(16));
                glVertexAttribPointer(n++, 4, GL_UNSIGNED_SHORT, GL_TRUE, 32, at(24));
            } else {
                if (d.kind != Draw::kPlain)
                    glEnableVertexAttribArray(n), glVertexAttribPointer(n++, 3, GL_FLOAT, GL_FALSE, 32, at(16));
                if (d.fog)
                    glEnableVertexAttribArray(n), glVertexAttribPointer(n++, 4, GL_UNSIGNED_BYTE, GL_TRUE, 32, at(28));
            }
            for (; n < 4; n++)
                glDisableVertexAttribArray(n);
        }
        if (d.kind != Draw::kPlain) {
            Texture* const own = d.texture != kNoSlot ? &textures_[d.texture] : nullptr;
            if (own)
                tex = own->id;
            else if (!d.copy)
                tex = targets_[d.source].tex;
            if (!was || tex != bound)
                glBindTexture(GL_TEXTURE_2D, bound = tex);
            if (!own || own->linear != d.linear) {
                const int how = d.linear ? GL_LINEAR : GL_NEAREST;
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, how), glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, how);
                if (own)
                    own->linear = d.linear;
            }
            if (own && own->wrap != d.wrap) {
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, d.wrap & 1 ? GL_REPEAT : GL_CLAMP_TO_EDGE);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, d.wrap & 2 ? GL_REPEAT : GL_CLAMP_TO_EDGE);
                own->wrap = d.wrap;
            }
        }
        if (!was || was->blend != d.blend || was->src != d.src || was->dst != d.dst || was->subtract != d.subtract) {
            if (d.blend) {
                glEnable(GL_BLEND);
                glBlendFuncSeparate(gl_factor(d.src), gl_factor(d.dst), GL_ONE, GL_ZERO);
                glBlendEquationSeparate(d.subtract ? GL_FUNC_REVERSE_SUBTRACT : GL_FUNC_ADD, GL_FUNC_ADD);
            } else {
                glDisable(GL_BLEND);
            }
        }
        if (!was || was->mask != d.mask)
            glColorMask(d.mask & 1, d.mask >> 1 & 1, d.mask >> 2 & 1, d.mask >> 3 & 1);
        if (!was || was->depth != d.depth || was->depth_write != d.depth_write) {
            if (d.depth && t.depth) {
                glEnable(GL_DEPTH_TEST);
                glDepthFunc(d.depth == 2 ? GL_GEQUAL : d.depth == 3 ? GL_GREATER : GL_ALWAYS);
                glDepthMask(d.depth_write);
            } else {
                glDisable(GL_DEPTH_TEST);
                glDepthMask(GL_FALSE);
            }
        }
        if (!was || !std::equal(d.clip, d.clip + 4, was->clip))
            glScissor(d.clip[0], d.clip[1], d.clip[2], d.clip[3]);
        if (on->times >= 0 && (!was || d.times[0] != was->times[0] || d.times[1] != was->times[1]))
            glUniform2f(on->times, d.times[0], d.times[1]);
        if (on->more >= 0 && (!was || d.ref != was->ref || d.fix != was->fix))
            glUniform2f(on->more, d.ref, d.fix);
        if (on->fog >= 0)
            glUniform3fv(on->fog, 1, d.fog_colour);
        if (on->alphas >= 0)
            glUniform2f(on->alphas, d.alphas[0], d.alphas[1]);
        glDrawArrays(GL_TRIANGLES, int(d.first), int(d.count));
        stats.draws++, stats.tests += d.test != 1;
        was = d.copy ? nullptr : &d;
    }
    if (failed)
        say("picture: %u draws without a program", failed);
    if (Target& t = targets_[f.shown]; t.fresh) { // nothing was drawn: black
        bind(t);
        glDisable(GL_SCISSOR_TEST);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        glClearColor(0, 0, 0, 1);
        glClear(GL_COLOR_BUFFER_BIT);
        t.fresh = false;
    }
    show(targets_[f.shown].tex, f.shape, false, f.fade);
}

void Screen::draw_pixels(const u32* px, int w, int h, float shape, bool cut) {
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, plain_);
    if (w != plain_w_ || h != plain_h_) {
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE), glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        plain_w_ = w, plain_h_ = h;
    } else {
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px);
    }
    static constexpr float kNone[4] = {};
    show(plain_, shape, cut, kNone);
}

} // namespace t4r
