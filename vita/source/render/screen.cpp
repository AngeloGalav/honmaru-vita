#include "render/screen.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <chrono>
#include <cmath>
#include <cstring>
#include <string_view>

#include "scene/canvas.h"

#ifdef __vita__
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/sysmem.h>
#include <vitaGL.h>
#include <vitashark.h>
#else
#include <EGL/egl.h>
#include <GLES2/gl2.h>
#include <GLES2/gl2ext.h>
#endif

#ifdef __vita__
extern "C" unsigned vgl_depth_reads, vgl_depth_keeps; // of the next pass the library begins (vita/build.sh)
#endif
namespace t4r {

void say(const char* format, ...); // the port's log

namespace {
// The programs are written once, in Cg's words, which OpenGL's language is given by names.
#ifdef __vita__
constexpr const char* kWords = "#define flat_tex(s, p) tex2D(s, p)\n#define over_q(s, p) tex2Dproj(s, p)\n";
constexpr const char* kSteps = "";
#else
constexpr const char* kSteps = "#extension GL_OES_standard_derivatives : enable\n";
constexpr const char* kWords = R"(#define float2 vec2
#define float3 vec3
#define float4 vec4
#define half4 vec4
#define half3 vec3
#define half float
#define lerp mix
#define atan2(y, x) atan(y, x)
#define ddx(v) dFdx(v)
#define ddy(v) dFdy(v)
#define flat_tex(s, p) texture2D(s, p)
#define over_q(s, p) texture2DProj(s, p)
)";
#endif

struct Name {
    const char *type, *name, *place;
};
// main() of either language, around the same body. What comes in and goes out is called by its name in it.
std::string program_text(bool fragment, std::initializer_list<Name> in, std::initializer_list<Name> out, std::initializer_list<Name> fixed, const std::string& body, bool depth = false) { // depth: a fragment puts its own out
#ifdef __vita__
    std::string t = kWords;
    t += "void main(\n";
    for (const Name& n : in)
        t += std::string("  ") + (fragment ? "in " : "") + n.type + " " + n.name + (fragment ? std::string(" : ") + n.place : "") + ",\n";
    for (const Name& n : fixed)
        t += std::string("  uniform ") + n.type + " " + n.name + ",\n";
    for (const Name& n : out)
        t += std::string("  out ") + n.type + " " + n.name + " : " + n.place + ",\n";
    if (depth)
        t += "  out float o_depth : DEPTH,\n";
    t += fragment ? "  out half4 o_colour : COLOR)\n" : "  out float4 o_place : POSITION)\n";
    return t + "{\n" + body + "}\n";
#else
    (void)depth;
    std::string t = fragment ? std::string(body.find("ddx(") != std::string::npos ? kSteps : "") + "precision highp float;\n" : "";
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
    return u32(d.kind) | u32(d.tfx) << 2 | u32(d.own_alpha) << 4 | u32(d.fog) << 5 | u32(d.test) << 6 | u32(d.half) << 9 | u32(d.fixed_alpha) << 10 | u32(d.lift) << 11 | u32(d.blend) << 12 | u32(d.gs_alpha) << 13 | u32(d.mesh) << 14 | u32(d.mesh && d.backdrop) << 15 | u32(d.skin) << 16 | u32(d.skin && d.mirror) << 17 | u32(d.skin ? d.shine : 0) << 18 | u32(d.joint) << 20 | u32(d.env) << 21 | u32(d.thrown) << 23 | u32(d.lamp) << 25 | u32(d.flat) << 26 | u32(d.floats) << 27;
}
Draw drawn_by(u32 key) { // a draw that has it
    Draw d;
    const auto bits = [&](u32 at, u32 n) { return u8(key >> at & ((1u << n) - 1)); };
    d.kind = Draw::Kind(bits(0, 2)), d.tfx = bits(2, 2), d.own_alpha = bits(4, 1), d.fog = bits(5, 1), d.test = bits(6, 3), d.half = bits(9, 1), d.fixed_alpha = bits(10, 1), d.lift = bits(11, 1);
    d.blend = bits(12, 1), d.gs_alpha = bits(13, 1), d.mesh = bits(14, 1), d.backdrop = bits(15, 1), d.skin = bits(16, 1), d.mirror = bits(17, 1), d.shine = bits(18, 2), d.joint = bits(20, 1), d.env = bits(21, 2), d.thrown = bits(23, 2), d.lamp = bits(25, 1), d.flat = bits(26, 1), d.floats = bits(27, 1);
    return d;
}
constexpr u32 kProgramList = 0x32475250; // "PRG2": another when a key's bits mean something else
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
    if (!fragment) { // where a mesh's place lies among the program's numbers: one after the other, it is given in one call
        std::vector<u32> whole((code.size() + 3) / 4);
        std::memcpy(whole.data(), code.data(), code.size());
        u32 at = 0;
        rows_ = 0;
        for (const char* const name : {"row0", "row1", "row2", "row3", "lit"}) {
            const SceGxmProgramParameter* const is = sceGxmProgramFindParameterByName(reinterpret_cast<const SceGxmProgram*>(whole.data()), name);
            if (!is || sceGxmProgramParameterGetType(is) != SCE_GXM_PARAMETER_TYPE_F32 || (rows_ && sceGxmProgramParameterGetResourceIndex(is) != at + 4))
                break;
            at = sceGxmProgramParameterGetResourceIndex(is), rows_++;
        }
    }
#else
    static const bool es = std::string_view(reinterpret_cast<const char*>(glGetString(GL_VERSION))).starts_with("OpenGL ES");
    const char* const at[2] = {es ? "" : "#version 130\n#define gl_FragDepthEXT gl_FragDepth\n", text.c_str()}; // the other: view --cover
    glShaderSource(s, 2, at, nullptr);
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

// The depth is the GS's, the nearest the greatest, so what is behind the eye is past z = +w. Turned round, with the nearest at -w as other
// programs have it, far layers fall together: 12,193 wrong pixels on stage 9 where there were 3,863 (PC).
// The GS's pixel up to the blend, for one way of drawing. Colours are 0 to 1; alphas are one at the GS's 128.
const Screen::Program& Screen::program(const Draw& d) {
    const auto [at, first] = made_.try_emplace(program_key(d));
    Program& p = at->second;
    if (!first)
        return p;
    const bool tex = d.kind != Draw::kPlain, sheet = d.kind == Draw::kSheet;
    const std::string_view texel = d.env == 3 ? "  float2 seen = float2(abs(ddx(uv.x)) + abs(ddy(uv.x)) > 1.01 * (abs(ddx(uv.z)) + abs(ddy(uv.z))) + 0.000001 ? uv.z : uv.x, uv.y);\n  half4 t = flat_tex(picture, seen);\n" : d.mesh ? "  half4 t = flat_tex(picture, uv);\n" : "  half4 t = over_q(picture, uv);\n";
    // A fighter's place and normal by its bones, then its three lights (docs/specs/character_render.md §3 and 4 of honmaru).
    std::string held;
    if (d.skin) {
        // The numbers come whole, as sh2-vita has them: with a half added to be cut off, the console's program may take the next row for some.
        held = "  float4 b = bones * 3.0;\n  float4 r0 = bone[int(b.x)] * weights.x + bone[int(b.y)] * weights.y + bone[int(b.z)] * weights.z + bone[int(b.w)] * weights.w;\n";
        for (const char* k : {"1", "2"})
            held += std::string("  float4 r") + k + " = bone[int(b.x) + " + k + "] * weights.x + bone[int(b.y) + " + k + "] * weights.y + bone[int(b.z) + " + k + "] * weights.z + bone[int(b.w) + " + k + "] * weights.w;\n";
        held += "  float4 a1 = float4(at, 1.0);\n  float3 h = float3(dot(r0, a1), dot(r1, a1), dot(r2, a1));\n"
                "  float3 n = normalize(float3(dot(r0.xyz, nrm), dot(r1.xyz, nrm), dot(r2.xyz, nrm)));\n"
                "  float3 side = light[0].xyz * n.x + light[1].xyz * n.y + light[2].xyz * n.z;\n  float3 l = max(side, float3(0.0, 0.0, 0.0));\n"
                "  float3 c = ambient.xyz + (hue[0].xyz * l.x + hue[1].xyz * l.y + hue[2].xyz * l.z) * rgba.xyz;\n";
        if (d.shine) {
            held += "  float m = dot(towards.xyz, float3(0.0, 0.0, 1.0) - 2.0 * n.z * n);\n  float3 s = (side.x >= 0.0 && m > 0.0) ? hue[0].xyz * rgba.xyz * (power.y * pow(m, power.x)) : float3(0.0, 0.0, 0.0);\n";
            held += d.shine == 2 ? "  c = s;\n" : "  c = min(c, float3(1.0, 1.0, 1.0)) + s;\n";
        }
        held += "  colour = float4(min(c, float3(1.0, 1.0, 1.0)), rgba.w) * tint;\n  float4 p = row0 * h.x + row1 * h.y + row2 * h.z + row3;\n"
                // some parts have another w for their depth and texture, not for their place
                "  float near = p.w - stq.z;\n  o_place = float4(p.xy * (near / p.w), p.z, near);\n";
    }
    // A thing of two bones a corner: a place and a normal in the space of each, added; the bones go to the GS's coordinates.
    std::string tied;
    if (d.joint) {
        tied = "  float4 b = bones * 7.0;\n  float4 g = float4(0.0, 0.0, 0.0, 0.0);\n  float3 l = float3(0.0, 0.0, 0.0);\n";
        for (const auto& [of, place, normal] : {std::array<std::string, 3>{"int(b.x)", "at", "na"}, {"int(b.y)", "bt", "nb"}}) {
            tied += "  g += joint[" + of + "] * " + place + ".x + joint[" + of + " + 1] * " + place + ".y + joint[" + of + " + 2] * " + place + ".z + joint[" + of + " + 3] * " + place + ".w;\n";
            tied += "  l += joint[" + of + " + 4].xyz * " + normal + ".x + joint[" + of + " + 5].xyz * " + normal + ".y + joint[" + of + " + 6].xyz * " + normal + ".z;\n";
        }
        tied += "  l = max(l, float3(0.0, 0.0, 0.0));\n  float3 c = ambient.xyz + hue[0].xyz * l.x + hue[1].xyz * l.y + hue[2].xyz * l.z;\n"
                "  colour = float4(clamp(c, float3(0.0, 0.0, 0.0), float3(1.0, 1.0, 1.0)), ambient.w) * tint;\n"
                "  float4 p = row0 * g.x + row1 * g.y + row2 * g.z + row3 * g.w;\n  o_place = p;\n";
    }
    if (d.flat) // a silhouette: seen from the light, all of it at one depth
        tied = tied.substr(0, tied.find("  l = max")) + "  colour = float4(0.50196, 0.50196, 0.50196, 0.50196) * tint;\n  float4 p = row0 * g.x + row1 * g.y + row3;\n  p.z = 0.0;\n  o_place = p;\n";
    // What is lit or mirrors, as gs/mesh.cpp's shade() has it.
    std::string shone, where = "stq.xy";
    if (d.shaded()) {
        shone = "  float4 p = row0 * at.x + row1 * at.y + row2 * at.z + row3;\n";
        shone += d.backdrop ? "  p.z = 0.5 * lit.w * p.w;\n" : d.thrown ? "" : "  p.z += stq.z * lit.w * p.w;\n";
        shone += "  o_place = p;\n";
        if (d.env || d.lamp)
            shone += "  float3 n = float3(oct.x, oct.y, 1.0 - abs(oct.x) - abs(oct.y));\n  float under = max(-n.z, 0.0);\n"
                     "  n.x += n.x >= 0.0 ? -under : under;\n  n.y += n.y >= 0.0 ? -under : under;\n  n = normalize(n);\n";
        if (d.env == 1 || d.env == 3) {
            shone += "  float3 v = view[3].xyz - (world[0].xyz * at.x + world[1].xyz * at.y + world[2].xyz * at.z + world[3].xyz);\n";
            shone += d.env == 1 ? "  v.y = v.y * 3.0;\n" : "";
            shone += "  v = normalize(v);\n  float3 m = world[0].xyz * n.x + world[1].xyz * n.y + world[2].xyz * n.z;\n  float3 r = m * (2.0 * dot(v, m)) - v;\n";
            if (d.env == 1)
                where = "float2((1.0 + r.x) * 0.5, (1.0 + r.z) * 0.5)";
            else // the turn, and the same a turn farther where it is under half: a triangle over the seam is right in one of them
                shone += "  float turn = atan2(r.z, r.x) * 0.15915494 + 0.5;\n  float next = turn < 0.5 ? turn + 1.0 : turn;\n";
        } else if (d.env == 2) {
            shone += "  float3 r = view[0].xyz * n.x + view[1].xyz * n.y + view[2].xyz * n.z;\n", where = "float2((1.0 + r.x) * 0.5, (1.0 + r.y) * 0.5)";
        }
        if (d.thrown)
            shone += std::string("  float4 r = view[0] * at.x + view[1] * at.y + view[2] * at.z + view[3];\n  colour = float4(0.50196, 0.50196, 0.50196, ") + (d.thrown == 1 ? "0.50196" : "0.0") + ") * tint;\n", where = "r.xy";
        else if (d.lamp)
            shone += "  float3 l = max(lamps[0].xyz * n.x + lamps[1].xyz * n.y + lamps[2].xyz * n.z, float3(0.0, 0.0, 0.0));\n"
                     "  float3 c = lights[3].xyz + (lights[0].xyz * l.x + lights[1].xyz * l.y + lights[2].xyz * l.z) * rgba.xyz;\n"
                     "  colour = float4(min(c, float3(1.0, 1.0, 1.0)), rgba.w * lit.z) * tint;\n";
        else
            shone += "  colour = float4(rgba.xyz, rgba.w * lit.z) * tint;\n";
    }
    std::string v = d.joint ? tied : d.shaded() ? shone : d.skin ? held : d.mesh ? std::string("  float4 p = row0 * at.x + row1 * at.y + row2 * at.z + row3;\n") + (d.backdrop ? "  p.z = 0.5 * lit.w * p.w;\n" : "  p.z += stq.z * lit.w * p.w;\n") +
                                 "  o_place = p;\n  colour = float4(rgba.xyz, rgba.w * lit.z) * tint;\n"
                           : "  o_place = float4(at.x * size.x - 1.0, at.y * size.y - 1.0, at.z, 1.0);\n  colour = rgba * tint;\n";
    if (sheet)
        v += "  uv = st;\n  edge = limit;\n";
    else if (tex)
        v += d.joint ? "  uv = st * map.xy + map.zw;\n" : d.mirror ? "  uv = (float2(1.0, 1.0) + n.xy + float2(ambient.w, towards.w)) * 0.5 * map.xy + map.zw;\n" : d.env == 3 ? "  uv = float3(turn * map.x + map.z, -(r.y * 0.5 + 0.5) * map.y + map.w, next * map.x + map.z);\n" : d.mesh ? "  uv = " + where + " * map.xy + map.zw;\n" : "  uv = stq;\n";
    if (d.fog)
        v += d.thrown ? "  far = 0.0;\n" : d.mesh ? "  far = clamp(lit.x + lit.y * p.w, 0.0, 1.0);\n" : "  far = misc.x;\n";
    std::string f;
    if (tex) {
        f += sheet ? "  half4 t = flat_tex(picture, clamp(uv, edge.xy, edge.zw));\n" : std::string(texel);
        if (d.gs_alpha && d.tfx != 0)
            f += "  t.a *= 1.9921875;\n";
        if (d.half)
            f += "  t.a = t.a > 0.5 ? half(alphas.y) : half(alphas.x);\n";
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
        f += "  c.rgb = lerp(half3(fog), half3(clamp(c.rgb, 0.0, 1.0)), far);\n";
    if (d.lift)
        f += "  c.rgb = half3(1.0, 1.0, 1.0) * max(half(times.x) + half(times.y) * c.a, half(0.0));\n";
    else if (d.blend)
        f += "  c.rgb = clamp(c.rgb, 0.0, 1.0) * (half(times.x) + half(times.y) * c.a);\n";
    if (d.fixed_alpha)
        f += "  c.a = more.y;\n";
    f += "  o_colour = c;\n";
    if (!d.floats) { // a bare number is a float in Cg, and makes the sum around it one: the chip does two halves at once, and cuts to 0 to 1 for nothing
#ifdef __vita__
        constexpr const char* kUnit = "saturate(c.rgb)";
#else
        constexpr const char* kUnit = "clamp(c.rgb, 0.0, 1.0)";
#endif
        const auto put = [&](std::string_view was, std::string_view is) {
            for (size_t at = 0; (at = f.find(was, at)) != std::string::npos; at += is.size())
                f.replace(at, was.size(), is);
        };
        put("half3(clamp(c.rgb, 0.0, 1.0))", kUnit), put("clamp(c.rgb, 0.0, 1.0)", kUnit);
        put("t.a *= 1.9921875", "t.a *= half(1.9921875)"), put("colour.a * 0.50196", "colour.a * half(0.50196)"), put("t.a > 0.5", "t.a > half(0.5)");
        put("more.x - 0.00196", "half(more.x - 0.00196)"), put("more.x + 0.00196", "half(more.x + 0.00196)"), put("more.x - 0.00391", "half(more.x - 0.00391)");
        put("abs(c.a - more.x) > 0.00391", "abs(c.a - half(more.x)) > half(0.00391)"), put("abs(c.a - more.x) <= 0.00391", "abs(c.a - half(more.x)) <= half(0.00391)");
        put("c.a = more.y", "c.a = half(more.y)");
    }

    std::vector<Name> in = {{"float3", "at", ""}, {"float4", "rgba", ""}}, across = {{"half4", "colour", "TEXCOORD0"}};
    const char* names[8] = {"at", "rgba"};
    int n = 2;
    if (d.joint) {
        in = {{"float4", "at", ""}, {"float4", "bt", ""}, {"float4", "na", ""}, {"float4", "nb", ""}, {"float4", "bones", ""}, {"float2", "st", ""}};
        n = 0;
        for (const char* k : {"at", "bt", "na", "nb", "bones", "st"})
            names[n++] = k;
        if (tex)
            across.push_back({"float2", "uv", "TEXCOORD1"});
        if (d.fog)
            across.push_back({"half", "far", "TEXCOORD2"});
    } else if (sheet) {
        in.push_back({"float2", "st", ""}), in.push_back({"float4", "limit", ""});
        names[n++] = "st", names[n++] = "limit";
        across.push_back({"float2", "uv", "TEXCOORD1"}), across.push_back({"float4", "edge", "TEXCOORD2"});
    } else {
        if (d.skin)
            in.push_back({"float3", "nrm", ""}), in.push_back({"float4", "bones", ""}), in.push_back({"float4", "weights", ""}), names[n++] = "nrm", names[n++] = "bones", names[n++] = "weights";
        if (tex || d.mesh)
            in.push_back({"float3", "stq", ""}), names[n++] = "stq";
        if (d.shaded())
            in.push_back({"float2", "oct", ""}), names[n++] = "oct";
        if (tex)
            across.push_back({d.mesh && d.env != 3 ? "float2" : "float3", "uv", "TEXCOORD1"});
        if (d.fog && !d.mesh)
            in.push_back({"float4", "misc", ""}), names[n++] = "misc";
        if (d.fog)
            across.push_back({"half", "far", "TEXCOORD2"});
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
        case 5: return use({l[0], l[1], l[2], l[3], l[4]});
        default: return use({l[0], l[1], l[2], l[3], l[4], l[5]});
        }
    };
    using List = std::initializer_list<Name>;
    const std::string vt = list(in, [&](List i) { return list(across, [&](List a) {
        if (d.joint)
            return program_text(false, i, a, {{"float4", "tint", ""}, {"float4", "row0", ""}, {"float4", "row1", ""}, {"float4", "row2", ""}, {"float4", "row3", ""}, {"float4", "lit", ""}, {"float4", "map", ""},
                                              {"float4", "joint[126]", ""}, {"float4", "hue[3]", ""}, {"float4", "ambient", ""}}, v);
        if (d.shaded())
            return program_text(false, i, a, {{"float4", "tint", ""}, {"float4", "row0", ""}, {"float4", "row1", ""}, {"float4", "row2", ""}, {"float4", "row3", ""}, {"float4", "lit", ""}, {"float4", "map", ""},
                                              {"float4", "world[4]", ""}, {"float4", "view[4]", ""}, {"float4", "lamps[3]", ""}, {"float4", "lights[4]", ""}}, v);
        if (d.skin)
            return program_text(false, i, a, {{"float4", "tint", ""}, {"float4", "row0", ""}, {"float4", "row1", ""}, {"float4", "row2", ""}, {"float4", "row3", ""}, {"float4", "lit", ""}, {"float4", "map", ""},
                                              {"float4", "bone[60]", ""}, {"float4", "light[3]", ""}, {"float4", "hue[3]", ""}, {"float4", "ambient", ""}, {"float4", "towards", ""}, {"float2", "power", ""}}, v);
        return d.mesh ? program_text(false, i, a, {{"float4", "tint", ""}, {"float4", "row0", ""}, {"float4", "row1", ""}, {"float4", "row2", ""}, {"float4", "row3", ""}, {"float4", "lit", ""}, {"float4", "map", ""}}, v)
                      : program_text(false, i, a, {{"float2", "size", ""}, {"float4", "tint", ""}}, v); }); });
    const std::string ft = list(across, [&](List a) { return list(fixed, [&](List x) { return program_text(true, a, {}, x, f); }); });
    std::string err;
    p.id = link(vt, ft, names, err);
    if (!p.id) {
        say("picture: %s", err.c_str());
        return p;
    }
    // What its own numbers take in vitaGL's ring at each change, whole 64 bytes of it (vita/build.sh).
    p.vertex_bytes = ((d.joint ? 137 : d.shaded() ? 22 : d.skin ? 76 : d.mesh ? 7 : 2) * 16 + 63) & ~63u;
    p.fragment_bytes = d.half || d.test != 1 || d.fixed_alpha || d.blend || d.lift || d.fog ? 64 : 0;
    p.rows = std::max(1, rows_);
    if (d.mesh)
        whole_ += rows_ == 5, places_++;
    glUseProgram(p.id);
    p.size = glGetUniformLocation(p.id, "size"), p.tint = glGetUniformLocation(p.id, "tint");
    p.times = glGetUniformLocation(p.id, "times"), p.more = glGetUniformLocation(p.id, "more");
    p.fog = glGetUniformLocation(p.id, "fog"), p.alphas = glGetUniformLocation(p.id, "alphas");
    p.picture = glGetUniformLocation(p.id, "picture");
    if (d.mesh) {
        static constexpr const char* kRows[4] = {"row0", "row1", "row2", "row3"};
        for (int k = 0; k < 4; k++)
            p.row[k] = glGetUniformLocation(p.id, kRows[k]);
        p.lit = glGetUniformLocation(p.id, "lit"), p.map = glGetUniformLocation(p.id, "map");
        if (d.shaded())
            p.world = glGetUniformLocation(p.id, "world"), p.view = glGetUniformLocation(p.id, "view"), p.light = glGetUniformLocation(p.id, "lamps"), p.hue = glGetUniformLocation(p.id, "lights");
        if (d.joint)
            p.bone = glGetUniformLocation(p.id, "joint"), p.hue = glGetUniformLocation(p.id, "hue"), p.ambient = glGetUniformLocation(p.id, "ambient");
        if (d.skin) {
            p.bone = glGetUniformLocation(p.id, "bone"), p.light = glGetUniformLocation(p.id, "light"), p.hue = glGetUniformLocation(p.id, "hue");
            p.ambient = glGetUniformLocation(p.id, "ambient"), p.towards = glGetUniformLocation(p.id, "towards"), p.power = glGetUniformLocation(p.id, "power");
        }
    }
    if (p.picture >= 0)
        glUniform1i(p.picture, 0);
    // The colour's scale: times 255 / 128 where it multiplies a texture; its alpha always.
    const float scale = tex && d.tfx != 1 ? 255.0f / 128 : 1;
    glUniform4f(p.tint, scale, scale, scale, (255.0f / 128) * (d.gs_alpha && d.tfx == 0 ? 255.0f / 128 : 1));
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
    {
#ifdef __vita__
        const std::string head, out = "  o_depth = ";
#else
        const std::string head = "#extension GL_EXT_frag_depth : enable\n", out = "  gl_FragDepthEXT = ";
#endif
        const std::string shrink = head + program_text(true, {{"float2", "uv", "TEXCOORD0"}}, {}, {{"sampler2D", "picture", ""}, {"float4", "fade", ""}},
            "  float2 at = uv * fade.xy;\n  float a = flat_tex(picture, at + float2(-fade.z, -fade.w)).x, b = flat_tex(picture, at + float2(fade.z, -fade.w)).x;\n"
            "  float c = flat_tex(picture, at + float2(-fade.z, fade.w)).x, d = flat_tex(picture, at + fade.zw).x;\n" + out + "min(min(a, b), min(c, d));" + "\n  o_colour = half4(0.0, 0.0, 0.0, 1.0);\n", true);
        const std::string lay = program_text(true, {{"float2", "uv", "TEXCOORD0"}}, {}, {{"sampler2D", "picture", ""}}, "  o_colour = flat_tex(picture, uv);\n");
        shrink_.id = link(v, shrink, names, err), lay_.id = shrink_.id ? link(v, lay, names, err) : 0;
        if (!lay_.id)
            return false;
        glUseProgram(shrink_.id), glUniform1i(glGetUniformLocation(shrink_.id, "picture"), 0);
        shrink_.fog = glGetUniformLocation(shrink_.id, "fade");
        glUseProgram(lay_.id), glUniform1i(glGetUniformLocation(lay_.id, "picture"), 0);
    }
    glGenBuffers(1, &corners_), glGenBuffers(4, mesh_), glGenBuffers(1, &order_), glGenBuffers(1, &quad_), glGenTextures(1, &plain_);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glDisable(GL_CULL_FACE);
#ifndef __vita__
    const auto control = reinterpret_cast<PFNGLCLIPCONTROLEXTPROC>(eglGetProcAddress("glClipControlEXT"));
    if (!control)
        return err = "no glClipControlEXT", false;
    control(GL_LOWER_LEFT_EXT, GL_ZERO_TO_ONE_EXT);
#endif
    plain_depth(true);
    if (!programs_.empty())
        beforehand();
    return true;
}

// The programs met before, made before the first picture: a new one in a fight stops it for a third of a second the first time, and for
// some milliseconds later. The list grows by itself; the package has one from a PC's runs (tools/view --programs).
void Screen::beforehand() {
    u32 made = 0;
    for (const std::string& path : {programs_ + "/list.txt", std::string("app0:/programs.txt")}) {
        std::FILE* const f = std::fopen(path.c_str(), "r");
        if (!f)
            continue;
        unsigned key = 0; // one a line
        if (std::fscanf(f, "%x", &key) == 1 && key == kProgramList)
            while (std::fscanf(f, "%x", &key) == 1)
                if (const Draw d = drawn_by(key); program_key(d) == key && !made_.contains(key))
                    program(d), made++;
        std::fclose(f);
    }
    written_ = made ? made_.size() : 0;
    say("picture: %u programs made beforehand; of %u for meshes, %u take a place in one call", made, places_, whole_);
}
void Screen::remember() {
    if (programs_.empty() || made_.size() == written_)
        return;
    if (std::FILE* f = std::fopen((programs_ + "/list.txt").c_str(), "w")) {
        std::fprintf(f, "%X\n", unsigned(kProgramList));
        for (const auto& [key, p] : made_)
            std::fprintf(f, "%X\n", unsigned(key));
        std::fclose(f);
    }
    written_ = made_.size();
}

bool Screen::room(Frame* frames, int n, u32 corners, u32 order) {
    // The order of the meshes that stay, then that of each picture, in one piece: a draw's is found from the same beginning.
    const u32 stays = 3 * Meshes::kFixed;
#ifdef __vita__
    orders_ = static_cast<u16*>(vglAlloc((stays + u32(n) * order) * 2, VGL_MEM_RAM));
#else
    orders_ = static_cast<u16*>(::operator new((stays + u32(n) * order) * 2));
#endif
    if (!orders_)
        return false;
    for (int k = 0; k < n; k++) {
        const size_t bytes = size_t(corners) * sizeof(Corner);
#ifdef __vita__
        frames[k].corners = static_cast<Corner*>(vglAlloc(u32(bytes), VGL_MEM_RAM));
#else
        frames[k].corners = static_cast<Corner*>(::operator new(bytes));
#endif
        if (!frames[k].corners)
            return false;
        frames[k].room = corners, frames[k].order = orders_, frames[k].order_from = stays + u32(k) * order, frames[k].order_room = frames[k].order_from + order;
    }
    return true;
}

bool Screen::room(Meshes& m, u32 parts) {
    const bool more = parts < Meshes::kParts; // room for the number of one more part
    const size_t bytes = (size_t(parts) * Meshes::kPart + (more ? Meshes::kMoving * Meshes::kPictures : 0)) * sizeof(gs::MeshCorner);
#ifdef __vita__
    m.corners = static_cast<gs::MeshCorner*>(vglAlloc(u32(bytes), VGL_MEM_RAM)); // the video memory is full in a fight
#else
    m.corners = static_cast<gs::MeshCorner*>(::operator new(bytes));
#endif
    if (!m.corners)
        return false;
    m.parts = parts, m.moving = more ? parts : 0, m.fixed = parts <= 3 ? orders_ : nullptr;
    meshes_ = &m;
    return true;
}

void Screen::drop(Target& t) {
#ifdef __vita__
    // vitaGL gives a texture's memory back at once when it was not read lately, but the chip may still be drawing into it.
    if (t.fbo)
        glFinish();
#endif
    if (t.fbo)
        glDeleteFramebuffers(1, &t.fbo);
    if (t.tex)
        glDeleteTextures(1, &t.tex);
    if (t.depth)
#ifdef __vita__
        glDeleteRenderbuffers(1, &t.depth);
#else
        glDeleteTextures(1, &t.depth);
#endif
    t = {};
}

void Screen::make(Target& t, const TargetSize& want, int shift) {
    drop(t);
    t.key = want.key, t.w = want.w, t.h = want.h, t.shift = shift < 0 ? want.half : shift;
    const int by = (1 << t.shift) - 1, across = (t.w + by) >> t.shift, down = (t.h + by) >> t.shift;
    glGenTextures(1, &t.tex);
    glBindTexture(GL_TEXTURE_2D, t.tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, across, down, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR), glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE), glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glGenFramebuffers(1, &t.fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, t.fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t.tex, 0);
#ifndef __vita__
    if (want.depth) { // read again by small ones
        glGenTextures(1, &t.depth);
        glBindTexture(GL_TEXTURE_2D, t.depth);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_STENCIL_OES, across, down, 0, GL_DEPTH_STENCIL_OES, GL_UNSIGNED_INT_24_8_OES, nullptr); // 24 bits: of 32 the chip rounds otherwise
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST), glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE), glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, t.depth, 0);
        glBindTexture(GL_TEXTURE_2D, t.tex);
    }
#else
    if (want.depth) {
        glGenRenderbuffers(1, &t.depth);
        glBindRenderbuffer(GL_RENDERBUFFER, t.depth);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT32F, across, down);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, t.depth);
    }
    if (SceKernelMemBlockInfo in = {.size = sizeof in}; sceKernelGetMemBlockInfoByAddr(vglGetTexDataPointer(GL_TEXTURE_2D), &in) >= 0)
        t.slow = in.type != SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW,
        say("picture: target %X, %dx%d, depth %d, in memory of type %X; %u KB of video memory free", t.key, across, down, want.depth, unsigned(in.type), unsigned(vglMemFree(VGL_MEM_VRAM) / 1024));
#endif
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
        if (t.key != want.key || t.w != want.w || t.h != want.h || t.shift != int(want.half) || !t.fbo || (want.depth && !t.depth))
            make(t, want);
#ifdef __vita__
        else if (t.slow && f.number % 64 == 0 && !f.draws.empty() && vglMemFree(VGL_MEM_VRAM) > size_t(t.w + 64) * size_t(t.h + 32) * (t.depth ? 8 : 4) + (1 << 20))
            make(t, want); // there is room now; what was in it is drawn anew
#endif
        t.fresh |= want.wipe;
        if (want.key == 0 && want.depth && (less_.w != t.w || less_.h != t.h || less_.shift != small_shift)) { // now, as there is room for it
            make(less_, {~1u, t.w, t.h, true, false, true}, small_shift);
            make(more_, {~2u, t.w, t.h, true, false, true}, small_shift);
        }
    }
}

// Draws go on in the small picture: clear, and of each four pixels as deep as the farthest is so far. By the nearest a dark edge stands round the
// fighters in the fog.
void Screen::begin_small(Target& t, const s16 (&box)[4], bool second) {
    // Laid over the picture with a pixel of the small one more on each side, for the filter; begun with two more than that, which it may ask.
    const float one = float(1 << less_.shift);
    for (int k = 0; k < 2; k++)
        for (int i = 0; i < 4; i++) {
            const float size = float(i % 2 ? t.h : t.w), at = float(box[i]) + (i < 2 ? -one : one) * (k ? 3 : 1), whole = one * (i < 2 ? std::floor(at / one) : std::ceil(at / one));
            (k ? begun_box_ : second ? more_box_ : laid_box_)[i] = std::clamp(whole / size, 0.0f, 1.0f);
        }
    if (!seen_)
        glGenTextures(1, &seen_);
    unsigned depth = seen_;
    float u = 1;
#ifdef __vita__
    glBindTexture(GL_TEXTURE_2D, seen_); // t is bound; for a second run it is known already
    if (!second)
        vglTexImageDepthBuffer(GL_TEXTURE_2D);
    // vitaGL takes its rows for as long as the picture is wide; they are whole tiles.
    SceGxmTexture* const is = vglGetGxmTexture(GL_TEXTURE_2D);
    const int row = (t.w + SCE_GXM_TILE_SIZEX - 1) & ~(SCE_GXM_TILE_SIZEX - 1);
    sceGxmTextureInitLinear(is, sceGxmTextureGetData(is), SCE_GXM_TEXTURE_FORMAT_DF32M, unsigned(row), unsigned(t.h), 0);
    u = float(t.w) / float(row);
#else
    depth = t.depth;
#endif
    bind(second ? more_ : less_, false, false);
    glUseProgram(shrink_.id);
    glUniform4f(shrink_.fog, u, 1, float(1 << less_.shift) * 0.25f * u / float(t.w), float(1 << less_.shift) * 0.25f / float(t.h));
    glBindTexture(GL_TEXTURE_2D, depth);
    glDisable(GL_BLEND), glDisable(GL_SCISSOR_TEST), glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_ALWAYS), glDepthMask(GL_TRUE);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    corners_of_all(shrink_, begun_box_);
}

// Its colours come on top of what its alpha leaves of the target's.
void Screen::lay_small(Target& t, bool old, bool kept) {
    bind(t, old, kept);
    lay(less_, laid_box_);
}

void Screen::lay(const Target& small, const float (&box)[4]) {
    glUseProgram(lay_.id);
    glBindTexture(GL_TEXTURE_2D, small.tex);
    glDisable(GL_SCISSOR_TEST), glDisable(GL_DEPTH_TEST), glEnable(GL_BLEND);
    glDepthMask(GL_FALSE);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_FALSE);
    glBlendFuncSeparate(GL_ONE, GL_SRC_ALPHA, GL_ZERO, GL_ONE), glBlendEquationSeparate(GL_FUNC_ADD, GL_FUNC_ADD);
    corners_of_all(lay_, box);
}

void Screen::corners_of_all(const Program&, const float (&in)[4]) {
    float c[4][4];
    for (int k = 0; k < 4; k++) {
        const float u = in[k & 1 ? 2 : 0], v = in[k & 2 ? 3 : 1];
        c[k][0] = 2 * u - 1, c[k][1] = 2 * v - 1, c[k][2] = u, c[k][3] = v;
    }
    glBindBuffer(GL_ARRAY_BUFFER, quad_);
    glBufferData(GL_ARRAY_BUFFER, sizeof c, c, GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(0), glEnableVertexAttribArray(1);
    for (unsigned k = 2; k < 6; k++)
        glDisableVertexAttribArray(k);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 16, nullptr);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 16, reinterpret_cast<const void*>(uintptr_t(8)));
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}

#ifdef __vita__
// The game's textures as they are, of 16 or 256 colours (texels.h). False: not of the sizes there are for that.
bool Screen::indexed(Texture& t, const NewTexture& n) {
    const gs::Texture& from = *n.tex;
    if (from.idx.empty() || !n.pal || !shaper_.begin(from.idx.data(), from.w, from.h, n.pal->data(), n.half, !n.smooth))
        return false;
    const bool four = shaper_.four;
    glGenTextures(1, &t.id);
    glBindTexture(GL_TEXTURE_2D, t.id);
    glCompressedTexImage2D(GL_TEXTURE_2D, 1 - shaper_.levels, four ? GL_PALETTE4_RGBA8_OES : GL_PALETTE8_RGBA8_OES, shaper_.w, shaper_.h, 0, 0, nullptr);
    u8* to = static_cast<u8*>(vglGetTexDataPointer(GL_TEXTURE_2D));
    void* const colours = vglGetTexPaletteDataPointer(GL_TEXTURE_2D);
    if (!to || !colours)
        return false;
    std::memcpy(colours, n.pal->data(), four ? 64 : 1024);
    // It is drawn at once with its first level, and gets the smaller ones when there is time: they are most of the work, and a new view in a
    // fight brings sixty textures in one picture. Their room is there already.
    const std::vector<u8>& all = shaper_.make(true);
    std::memcpy(to, all.data(), all.size());
    sceGxmTextureInitSwizzled(vglGetGxmTexture(GL_TEXTURE_2D), to, four ? SCE_GXM_TEXTURE_FORMAT_P4_ABGR : SCE_GXM_TEXTURE_FORMAT_P8_ABGR, u32(shaper_.w), u32(shaper_.h), 1);
    sceGxmTextureSetPalette(vglGetGxmTexture(GL_TEXTURE_2D), colours);
    if (shaper_.levels > 1)
        without_.push_back(n);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR), glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT), glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    return true;
}
// A packed one with its smaller levels. Not by vitaGL's calls for them: with each level it moves the texture and frees the old place while the chip is still
// copying the level before into it, which then writes over the heap's own words (the crash of 2026-12-31). So the room is taken once, as for one of 256
// colours, a byte to a texel in both, and the processor fills it.
bool Screen::packed(Texture& t, const gs::Texture& from) {
    if (!from.packed)
        return false;
    const int levels = from.packed->levels;
    glGenTextures(1, &t.id);
    glBindTexture(GL_TEXTURE_2D, t.id);
    glCompressedTexImage2D(GL_TEXTURE_2D, 1 - levels, GL_PALETTE8_RGBA8_OES, from.w, from.h, 0, 0, nullptr);
    u8* const to = static_cast<u8*>(vglGetTexDataPointer(GL_TEXTURE_2D));
    if (!to) { // no room: without its smaller levels, by vitaGL
        glDeleteTextures(1, &t.id), t.id = 0;
        return false;
    }
    size_t at = 0; // in bytes, there and here
    for (int k = 0; k < levels; k++) {
        const int w = from.w >> k, h = from.h >> k;
        in_chips_order(from.packed->blocks.data() + at / 8, w, h, reinterpret_cast<u64*>(to + at)), at += size_t(w) * size_t(h);
    }
    sceGxmTextureInitSwizzled(vglGetGxmTexture(GL_TEXTURE_2D), to, SCE_GXM_TEXTURE_FORMAT_UBC3_ABGR, u32(from.w), u32(from.h), u32(levels));
    t.mips = levels > 1;
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, t.mips ? GL_LINEAR_MIPMAP_NEAREST : GL_LINEAR), glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT), glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    if (t.mips)
        sceGxmTextureSetLodBias(vglGetGxmTexture(GL_TEXTURE_2D), u32(31 + 8 * smaller_now_));
    return true;
}
// The smaller levels of one that is in use. What the chip is still drawing with it doesn't look at them: it was told of one level.
void Screen::smaller(Texture& t, const NewTexture& n) {
    if (!shaper_.begin(n.tex->idx.data(), n.tex->w, n.tex->h, n.pal->data(), n.half, true))
        return;
    glBindTexture(GL_TEXTURE_2D, t.id);
    u8* const to = static_cast<u8*>(vglGetTexDataPointer(GL_TEXTURE_2D));
    void* const colours = vglGetTexPaletteDataPointer(GL_TEXTURE_2D);
    if (!to || !colours)
        return;
    const std::vector<u8>& all = shaper_.make();
    const size_t first = size_t(shaper_.w) * size_t(shaper_.h) / (shaper_.four ? 2 : 1);
    std::memcpy(to + first, all.data() + first, all.size() - first);
    sceGxmTextureInitSwizzled(vglGetGxmTexture(GL_TEXTURE_2D), to, shaper_.four ? SCE_GXM_TEXTURE_FORMAT_P4_ABGR : SCE_GXM_TEXTURE_FORMAT_P8_ABGR, u32(shaper_.w), u32(shaper_.h), u32(shaper_.levels));
    sceGxmTextureSetPalette(vglGetGxmTexture(GL_TEXTURE_2D), colours);
    t.mips = true;
    sceGxmTextureSetLodBias(vglGetGxmTexture(GL_TEXTURE_2D), u32(31 + 8 * smaller_now_));
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, t.linear ? GL_LINEAR_MIPMAP_NEAREST : GL_NEAREST_MIPMAP_NEAREST), glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, t.linear ? GL_LINEAR : GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, t.wrap & 1 ? GL_REPEAT : GL_CLAMP_TO_EDGE), glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, t.wrap & 2 ? GL_REPEAT : GL_CLAMP_TO_EDGE);
}
#endif

// A texture's colours, with its alphas as they are, up to 255: the GS's 128 is one, and what is over it counts (the select's panels are
// 255 times 64). The programs scale them.
void Screen::textures(const Frame& f) {
    const auto begun = std::chrono::steady_clock::now();
    for (const u16 s : f.dropped)
        if (s < textures_.size() && textures_[s].id)
            glDeleteTextures(1, &textures_[s].id), textures_[s] = {};
    if (!f.dropped.empty() && !without_.empty())
        std::erase_if(without_, [&](const NewTexture& n) { return std::find(f.dropped.begin(), f.dropped.end(), n.slot) != f.dropped.end(); });
    for (const NewTexture& n : f.made) {
        if (n.slot >= textures_.size())
            textures_.resize(size_t(n.slot) + 64);
        Texture& t = textures_[n.slot];
        t = {0, true, 3, false};
        const gs::Texture& from = *n.tex;
#ifdef __vita__
        if (indexed(t, n) || packed(t, from))
            continue;
#endif
        u32 pal[256];
        if (n.pal)
            for (u32 i = 0; i < 256; i++)
                pal[i] = (*n.pal)[i];
        int w = from.w, h = from.h;
        const bool as_it_is = from.idx.empty() && !n.half;
        if (!as_it_is)
            texels_.resize(size_t(w) * size_t(h));
        const size_t all = size_t(w) * size_t(h);
        if (as_it_is)
            ;
        else if (!from.idx.empty() && n.pal)
            for (size_t i = 0; i < all; i++)
                texels_[i] = pal[from.idx[i]];
        else
            for (size_t i = 0; i < all; i++)
                texels_[i] = from.rgba[i];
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
        if (from.packed) {
            glCompressedTexImage2D(GL_TEXTURE_2D, 0, GL_COMPRESSED_RGBA_S3TC_DXT5_EXT, w, h, 0, w * h, from.packed->blocks.data()); // the first level alone, as all the others have on a PC
        } else if (from.blocks)
            glCompressedTexImage2D(GL_TEXTURE_2D, 0, GL_COMPRESSED_RGB_S3TC_DXT1_EXT, w, h, 0, w * h / 2, from.blocks);
        else
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, as_it_is ? from.rgba.data() : texels_.data());
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR), glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT), glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    }
#ifdef __vita__
    if (smaller_now_ != smaller_by) {
        smaller_now_ = smaller_by;
        for (const Texture& t : textures_)
            if (t.id && t.mips)
                glBindTexture(GL_TEXTURE_2D, t.id), sceGxmTextureSetLodBias(vglGetGxmTexture(GL_TEXTURE_2D), u32(31 + 8 * smaller_now_)); // in eighths of a level, 31 none
    }
    while (!without_.empty() && std::chrono::steady_clock::now() - begun < std::chrono::milliseconds(3)) {
        const NewTexture n = std::move(without_.front());
        without_.pop_front();
        smaller(textures_[n.slot], n);
    }
#endif
}

// A place's z over its w is the depth itself, 0 to 1 with 1 nearest. OpenGL's own -1 to 1 costs up to two of the GS's steps in rounding, and
// the stages have surfaces closer together than that. vitaGL's clear counts in OpenGL's way, and its depth can't be under 0.
void Screen::plain_depth(bool on) {
#ifdef __vita__
    glDepthRangef(on ? -1.0f : 0.0f, 1.0f);
#else
    (void)on;
#endif
}

// What the chip draws, it has tile by tile in memory of its own; a target's depth is read from the main one for that and written back after, 2 MB each way for a
// whole picture and at each turn to another target. Most of it is for nothing: the depth is wiped first in each picture, and nobody asks for it after the last.
// From the last draw to the first: is what the depth holds there still asked for?
void Screen::plan(const Frame& f) {
    const size_t n = f.draws.size();
    plan_.assign(n, 0), live_.resize(targets_.size());
    for (size_t k = 0; k < targets_.size(); k++) // what the next picture asks for is not known: as this one's before did
        live_[k] = !f.targets[k].wipe && targets_[k].asked;
    bool kept = false;
    for (size_t i = n; i-- > 0;) {
        const Draw& d = f.draws[i];
        const Draw* const next = i + 1 < n ? &f.draws[i + 1] : nullptr;
        const bool ends = !next || next->target != d.target || (next->copy && !next->again) || next->small != d.small;
        u8& live = live_[d.target];
        if (ends)
            kept = live;
        plan_[i] = u8((live ? kNext : 0) | (kept ? kKept : 0) | (ends ? kEnds : 0));
        if (d.levels && !d.small)
            live = 0;
        else if (d.depth >= 2 || d.small) // (a small run begins with it)
            live = 1;
        if (live)
            plan_[i] |= kOld;
    }
    for (size_t k = 0; k < targets_.size(); k++)
        targets_[k].asked = live_[k];
}

void Screen::bind(Target& t, bool old, bool kept) {
    if (!sheds || timed)
        old = kept = true;
    if (t.fresh)
        old = false;
    bind(t);
    if (!t.depth)
        old = kept = false;
    else {
        stats.passes++, stats.read += old, stats.kept += kept;
        if (old && !t.holds)
            stats.missed++;
        t.holds = kept;
    }
#ifdef __vita__
    vgl_depth_reads = old, vgl_depth_keeps = kept;
#else
    if (spoils && t.depth && !old) { // the nearest there is: what asks for it is gone
        glDisable(GL_SCISSOR_TEST), glDepthMask(GL_TRUE), glClearDepthf(1);
        glClear(GL_DEPTH_BUFFER_BIT);
    }
#endif
}

void Screen::bind(const Target& t) {
    glBindFramebuffer(GL_FRAMEBUFFER, t.fbo);
    const int by = (1 << t.shift) - 1;
    glViewport(0, 0, (t.w + by) >> t.shift, (t.h + by) >> t.shift);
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
#ifdef __vita__
    vgl_depth_reads = vgl_depth_keeps = !sheds;
#endif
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
#ifdef __vita__
    vgl_depth_reads = vgl_depth_keeps = 1; // for all that is not a picture
#endif
}

void Screen::note(unsigned tex, u32 number) {
    constexpr int kW = Watch::kW, kH = Watch::kH;
    if (!notes_[0].tex)
        for (auto& at : notes_) {
            glGenTextures(1, &at.tex), glBindTexture(GL_TEXTURE_2D, at.tex);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, kW, kH, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
            glGenFramebuffers(1, &at.fbo), glBindFramebuffer(GL_FRAMEBUFFER, at.fbo);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, at.tex, 0);
        }
    auto& to = notes_[noted_++ % kNotes];
    const auto keep = [&](const u32* px, u32 of) {
        const u32 n = watch->n;
        if (size_t(n + 1) * kW * kH > watch->px.size())
            return;
        u16* const out = &watch->px[size_t(n) * kW * kH];
        for (int k = 0; k < kW * kH; k++) {
            const u32 p = px[k];
            out[k] = u16((p >> 3 & 31) | (p >> 10 & 63) << 5 | (p >> 19 & 31) << 11);
        }
        out[0] = u16(of), out[1] = u16(of >> 16), watch->n = n + 1;
    };
#ifdef __vita__
    if (to.full) {
        glBindTexture(GL_TEXTURE_2D, to.tex);
        if (const void* const px = vglGetTexDataPointer(GL_TEXTURE_2D))
            keep(static_cast<const u32*>(px), to.number);
    }
    vgl_depth_reads = vgl_depth_keeps = !sheds;
#endif
    glBindFramebuffer(GL_FRAMEBUFFER, to.fbo);
    glViewport(0, 0, kW, kH);
    static constexpr float kNone[4] = {};
    quad(tex, true, -1, -1, 2, 2, 1, 1, kNone);
#ifdef __vita__
    vgl_depth_reads = vgl_depth_keeps = 1;
#else
    std::vector<u32> px(size_t(kW) * kH);
    glReadPixels(0, 0, kW, kH, GL_RGBA, GL_UNSIGNED_BYTE, px.data()), keep(px.data(), number);
#endif
    to.number = number, to.full = true;
}

void Screen::draw(const Frame& f) {
    if (f.number % 600 == 0)
        remember();
    stats = {};
    const auto us = [](std::chrono::steady_clock::time_point since) { return u32(std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - since).count()); };
    targets(f);
    const auto begun = std::chrono::steady_clock::now();
    textures(f);
    stats.made = u32(f.made.size()), stats.making_us = f.made.empty() ? 0 : us(begun);
    stats.corners = f.used, stats.tests = 0;
    glActiveTexture(GL_TEXTURE0);
    glBindBuffer(GL_ARRAY_BUFFER, corners_);
#ifdef __vita__
    vglBufferData(GL_ARRAY_BUFFER, f.corners);
#else
    glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(f.used * sizeof(Corner)), f.corners, GL_DYNAMIC_DRAW);
#endif
    if (meshes_ && meshes_->corners) {
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, order_);
#ifdef __vita__
        // Each part of them is a buffer of its own: vitaGL keeps where a number begins in 16 bits.
        for (u32 k = 0; k < meshes_->parts + (meshes_->moving != 0); k++)
            glBindBuffer(GL_ARRAY_BUFFER, mesh_[k]), vglBufferData(GL_ARRAY_BUFFER, meshes_->corners + k * Meshes::kPart);
        vglBufferData(GL_ELEMENT_ARRAY_BUFFER, f.order);
#else
        for (u32 k = 0; k < meshes_->parts + (meshes_->moving != 0); k++)
            glBindBuffer(GL_ARRAY_BUFFER, mesh_[k]), glBufferData(GL_ARRAY_BUFFER, (k < meshes_->parts ? Meshes::kPart : Meshes::kMoving * Meshes::kPictures) * sizeof(gs::MeshCorner), meshes_->corners + k * Meshes::kPart, GL_DYNAMIC_DRAW);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, GLsizeiptr(f.order_used * 2), f.order, GL_DYNAMIC_DRAW);
#endif
    }
#ifdef __vita__
    struct {
        u16 target;
        u32 first, n, corners, blends, tests;
        bool mesh, skin;
    } group{};
    const auto tell = [&] {
        const u32 t0 = sceKernelGetProcessTimeLow();
        glFinish();
        const u32 now = sceKernelGetProcessTimeLow();
        if (group.n)
            say("  chip: draws %u to %u (%s): %u corners, %u blended, %u tested, on %dx%d: %u us, and %u to tell", group.first, group.first + group.n, group.skin ? "fighters" : group.mesh ? "stage" : "strips", group.corners, group.blends,
                group.tests, targets_[group.target].w, targets_[group.target].h, now - t0, t0 - since_);
        group.n = 0, since_ = sceKernelGetProcessTimeLow();
    };
    if (timed)
        tell();
#endif
    const Draw* was = nullptr;  // whose numbers the program has
    const Draw* told = nullptr; // whose state the rest has: nothing that is of no program goes with one
    run_++;
    const Program* on = nullptr;
    unsigned bound = 0;
    int layout = -1;
    struct Piece {
        int on = -1; // not known
        bool one = false;
        int size = 0, step = 0;
        unsigned from = 0, type = 0, at = 0;
    } pieces[6];
    unsigned array = 0;          // the buffer that is bound
    int blends = -1, tests = -1; // whether blending and the depth's test are on: not known
    u32 failed = 0;
    u32 clipped = ~0u; // the target whose scissor is set, and to what
    s16 clip[4] = {};
    bool clip_all = false;
    u8 away = 0;
    const auto leave_out = [&](u8 side) {
        if (side == away)
            return;
        if (!side)
            glDisable(GL_CULL_FACE);
        else
            glCullFace(side == 1 ? GL_BACK : GL_FRONT), glEnable(GL_CULL_FACE);
        away = side;
    };
    plan(f);
    bool second = false;     // and that into the second one
    bool goes_on = false;    // the pass goes on behind something that is no draw of the list
    Target* small = nullptr; // what is drawn goes into the small picture, and then over this
#ifdef __vita__
    u32 lap = 0, lap_beside = 0;
    if (beside)
        stats.before_us = us(begun), lap_beside = beside(), lap = sceKernelGetProcessTimeLow();
#endif
    for (const Draw& d : f.draws) {
        bool vertex = false, fragment = false; // whether a number of that program's is set: vitaGL then gives the chip all of them anew
        if (&d + 2 < f.draws.data() + f.draws.size()) // they come from the other thread, in the main memory
            __builtin_prefetch(&d + 2), __builtin_prefetch(reinterpret_cast<const char*>(&d + 2) + 64), __builtin_prefetch(reinterpret_cast<const char*>(&d + 2) + 128);
        Target& t = targets_[d.target];
        unsigned tex = 0;
        const size_t nth = size_t(&d - f.draws.data());
        bool laid = goes_on && !d.small && !d.copy && nth && d.target == f.draws[nth - 1].target; // this target's pass has begun
        goes_on = false;
        const u8 now = plan_[nth], before = nth ? plan_[nth - 1] : 0;
        if (small && !(d.small && small == &t)) {
            leave_out(0);
            // Drawn on in at once, or only laid there.
            if (small == &t && !(d.copy && !d.again))
                lay_small(*small, now & kOld, now & kKept);
            else
                lay_small(*small, before & kNext, before & kNext);
            laid = small == &t && !(d.copy && !d.again);
            small = nullptr, told = nullptr, second = false;
        }
        const bool copies = d.copy && !d.again;
        if (copies || !told || told->target != d.target)
            leave_out(0); // not of what is cleared or copied
        if (d.copy)
            tex = copy_.tex;
        if (copies) { // the target as it is now
            if (!copy_.fbo || copy_.w != t.w || copy_.h != t.h)
                make(copy_, {~0u, t.w, t.h, false, false});
            bind(copy_, false, false);
            static constexpr float kNone[4] = {};
            quad(t.tex, false, -1, -1, 2, 2, 1, 1, kNone);
            told = nullptr, clipped = ~0u;
            tex = copy_.tex;
        }
        if (!told || told->target != d.target) {
            // (After a small run its pass has begun; before one it doesn't: the small one's does.)
            if (d.small && less_.fbo)
                t.fresh ? bind(t, false, true) : bind(t);
            else if (!laid)
                bind(t, now & kOld, now & kKept);
            clipped = ~0u;
            if (t.fresh) {
                glDisable(GL_SCISSOR_TEST);
                glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
                glDepthMask(GL_TRUE);
                glClearColor(0, 0, 0, t.key >= Canvas::kScreen ? 1.0f : 0.0f);
                glClearDepthf(0);
                plain_depth(false);
                glClear(GL_COLOR_BUFFER_BIT | (t.depth ? GL_DEPTH_BUFFER_BIT : 0));
                plain_depth(true);
                t.fresh = false;
            }
            told = nullptr;
        }
        if (d.small && !small && less_.fbo) {
            leave_out(0);
            begin_small(t, d.box), small = &t, told = nullptr, clipped = ~0u;
        } else if (small && d.second && !second && more_.fbo) {
            leave_out(0);
            begin_small(t, d.box, true), second = true, told = nullptr, clipped = ~0u;
        }
        const u32 key = program_key(d);
        if (!told || program_key(*told) != key) {
            const size_t known = made_.size();
            Near& near = near_[key * 0x9E3779B1u >> 24];
            const bool here = lean && near.program && near.key == key && !skip_tests;
            const auto before = here || (known && made_.contains(key)) ? std::chrono::steady_clock::time_point{} : std::chrono::steady_clock::now();
            if (here) {
                on = near.program;
            } else if (skip_tests && d.test != 1) {
                Draw whole = d;
                whole.test = 1;
                on = &program(whole);
            } else {
                on = &program(d), near = {key, on};
            }
            if (made_.size() != known)
                stats.programs_us += us(before);
            if (on->id)
                glUseProgram(on->id), vertex = fragment = true;
            was = keeps && on->run == run_ && on->last->target == d.target ? on->last : nullptr, stats.turns++; // its own numbers
            if (!keeps)
                told = nullptr;
        }
        if (!on->id) {
            failed++;
            continue;
        }
        if (!was) {
            if (on->size != -1)
                vertex = true, glUniform2f(on->size, 2.0f / float(t.w), 2.0f / float(t.h));
        }
        if (!told) {
            layout = -1, array = 0, blends = tests = -1;
            for (Piece& p : pieces)
                p = {};
        }
        const int want = d.joint ? 96 + d.part : d.shaded() ? 128 + d.part : d.mesh ? 64 + 2 * d.part + d.skin : d.kind == Draw::kSheet ? 2 : (d.kind != Draw::kPlain ? 1 : 0) | (d.fog ? 4 : 0);
        if (layout != want) {
            layout = want;
            if (!lean) {
                array = 0;
                for (Piece& p : pieces)
                    p = {};
            }
            const unsigned from = d.mesh ? mesh_[d.part] : corners_;
            // A piece of a corner: said only when it is another than the last program's there. The stages go from one layout to another all the time.
            const auto piece = [&](unsigned k, int size, unsigned type, bool one, int step, unsigned at) {
                Piece& p = pieces[k];
                if (p.on != 1)
                    glEnableVertexAttribArray(k), p.on = 1;
                if (p.from == from && p.size == size && p.type == type && p.one == one && p.step == step && p.at == at)
                    return;
                if (array != from)
                    glBindBuffer(GL_ARRAY_BUFFER, array = from);
                glVertexAttribPointer(k, size, type, one, step, reinterpret_cast<const void*>(uintptr_t(at)));
                p = {1, one, size, step, from, type, at};
            };
            unsigned n = 2;
            if (!d.joint && !d.skin)
                piece(0, 3, GL_FLOAT, false, 32, 0), piece(1, 4, GL_UNSIGNED_BYTE, true, 32, 12);
            if (d.joint) {
                const int step = sizeof(gs::MeshPair);
                piece(0, 4, GL_FLOAT, false, step, 0), piece(1, 4, GL_FLOAT, false, step, 16);
                piece(2, 4, GL_SHORT, true, step, 32), piece(3, 4, GL_SHORT, true, step, 40);
                piece(4, 4, GL_UNSIGNED_BYTE, false, step, 56), piece(5, 2, GL_FLOAT, false, step, 48);
                n = 6;
            } else if (d.skin) {
                const int step = 2 * sizeof(gs::MeshCorner);
                piece(0, 3, GL_FLOAT, false, step, 0), piece(1, 4, GL_UNSIGNED_BYTE, true, step, 12);
                piece(2, 3, GL_FLOAT, false, step, 32), piece(3, 4, GL_UNSIGNED_BYTE, false, step, 44);
                piece(4, 4, GL_FLOAT, false, step, 48), piece(5, 3, GL_FLOAT, false, step, 16);
                n = 6;
            } else if (d.kind == Draw::kSheet) {
                piece(n++, 2, GL_FLOAT, false, 32, 16);
                piece(n++, 4, GL_UNSIGNED_SHORT, true, 32, 24);
            } else {
                if (d.kind != Draw::kPlain || d.mesh)
                    piece(n++, 3, GL_FLOAT, false, 32, 16);
                if (d.shaded())
                    piece(n++, 2, GL_SHORT, true, 32, 28);
                if (d.fog && !d.mesh)
                    piece(n++, 4, GL_UNSIGNED_BYTE, true, 32, 28);
            }
            for (; n < 6; n++)
                if (pieces[n].on != 0)
                    glDisableVertexAttribArray(n), pieces[n].on = 0;
        }
        leave_out(d.mesh ? d.away : 0);
        if (d.kind != Draw::kPlain) {
            Texture* const own = d.texture != kNoSlot ? &textures_[d.texture] : nullptr;
            if (own)
                tex = own->id;
            else if (!d.copy)
                tex = targets_[d.source].tex;
            if (one_texture_ && own) {
                if (!small_) {
                    static constexpr u32 kGrey[64] = {};
                    glGenTextures(1, &small_), glBindTexture(GL_TEXTURE_2D, small_);
                    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 8, 8, 0, GL_RGBA, GL_UNSIGNED_BYTE, kGrey);
                    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR), glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                    bound = small_;
                }
                tex = small_;
            }
            if (!told || tex != bound)
                glBindTexture(GL_TEXTURE_2D, bound = tex);
            if (one_texture_ && own) {
                // its own, as it is
            } else if (!own || own->linear != d.linear) {
                const int how = d.linear ? GL_LINEAR : GL_NEAREST;
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, !own || !own->mips ? how : d.linear ? GL_LINEAR_MIPMAP_NEAREST : GL_NEAREST_MIPMAP_NEAREST), glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, how);
                if (own)
                    own->linear = d.linear;
            }
            if (!one_texture_ && own && own->wrap != d.wrap) {
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, d.wrap & 1 ? GL_REPEAT : GL_CLAMP_TO_EDGE);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, d.wrap & 2 ? GL_REPEAT : GL_CLAMP_TO_EDGE);
                own->wrap = d.wrap;
            }
        }
        if (!lean)
            blends = -1;
        if (!told || told->blend != d.blend || told->src != d.src || told->dst != d.dst || told->subtract != d.subtract) {
            if (d.blend) {
                if (blends != 1)
                    glEnable(GL_BLEND), blends = 1;
                glBlendFuncSeparate(gl_factor(d.src), gl_factor(d.dst), small ? GL_ZERO : GL_ONE, !small ? GL_ZERO : d.dst == Draw::kOne ? GL_ONE : GL_ONE_MINUS_SRC_ALPHA); // small: what is left of the other picture
                glBlendEquationSeparate(d.subtract ? GL_FUNC_REVERSE_SUBTRACT : GL_FUNC_ADD, GL_FUNC_ADD);
            } else if (blends != 0) {
                glDisable(GL_BLEND), blends = 0;
            }
        }
        if (!told || told->mask != d.mask)
            glColorMask(d.mask & 1, d.mask >> 1 & 1, d.mask >> 2 & 1, small || (d.mask >> 3 & 1));
        if (!told || told->depth != d.depth || told->depth_write != d.depth_write) {
            const bool asks = d.depth && t.depth;
            if (!lean)
                tests = -1;
            if (tests != int(asks))
                asks ? glEnable(GL_DEPTH_TEST) : glDisable(GL_DEPTH_TEST);
            if (asks && (tests != 1 || told->depth != d.depth))
                glDepthFunc(d.depth == 2 ? GL_GEQUAL : d.depth == 3 ? GL_GREATER : GL_ALWAYS);
            if (tests != int(asks) || (asks && told->depth_write != d.depth_write))
                glDepthMask(asks && d.depth_write);
            tests = asks;
        }
        // Only when it is another: vitaGL draws a scissor as a shape over the whole target, and does so at every call, for the same one or for
        // none too. Asked for again after each change of program, that was most of the chip's time (docs/HANDOFF.md, 2026-12-24).
        // That shape falls a column short of the right edge: none for the whole target.
        const bool all = d.clip[0] <= 0 && d.clip[1] <= 0 && d.clip[2] >= t.w && d.clip[3] >= t.h;
        if (clipped != d.target || all != clip_all || (!all && !std::equal(d.clip, d.clip + 4, clip))) {
            clipped = d.target, clip_all = all, std::copy(d.clip, d.clip + 4, clip), stats.clips++;
            if (all)
                glDisable(GL_SCISSOR_TEST);
            else
                {
                // The outermost points of a shadow's silhouette stay empty: the ground beyond it reads them. So its limits go inwards; others' outwards.
                const int by = small ? less_.shift : t.shift, more = (1 << by) - 1, low = t.shift && !small ? more : 0, x = (d.clip[0] + low) >> by, y = (d.clip[1] + low) >> by;
                const auto end = [&](int to) { return (to + more - low) >> by; };
                glEnable(GL_SCISSOR_TEST), glScissor(x, y, end(d.clip[0] + d.clip[2]) - x, end(d.clip[1] + d.clip[3]) - y);
            }
        }
        if (on->times != -1 && (!was || d.times[0] != was->times[0] || d.times[1] != was->times[1]))
            fragment = true, glUniform2f(on->times, d.times[0], d.times[1]);
        if (on->more != -1 && (!was || d.ref != was->ref || d.fix != was->fix))
            fragment = true, glUniform2f(on->more, d.ref, d.fix);
        if (on->fog != -1 && (!was || !keeps || !std::equal(d.fog_colour, d.fog_colour + 3, was->fog_colour)))
            fragment = true, glUniform3fv(on->fog, 1, d.fog_colour);
        if (on->alphas != -1 && (!was || !keeps || !std::equal(d.alphas, d.alphas + 2, was->alphas)))
            fragment = true, glUniform2f(on->alphas, d.alphas[0], d.alphas[1]);
        if (d.mesh) {
            if (!was || was->place != d.place) {
                const Place& p = f.places[d.place];
                static_assert(offsetof(Place, lit) == 64);
                const int rows = lean ? on->rows : 1;
                vertex = true, glUniform4fv(on->row[0], rows, p.row[0]); // vitaGL puts as many as it is told of from there on
                for (int k = rows; k < 4; k++)
                    vertex = true, glUniform4fv(on->row[k], 1, p.row[k]);
                if (rows < 5)
                    vertex = true, glUniform4fv(on->lit, 1, p.lit);
            }
            if (d.shaded() && (!was || was->hold != d.hold)) {
                const Lamps& s = f.lamps[d.hold];
                if (on->world != -1)
                    vertex = true, glUniform4fv(on->world, 4, s.world[0]);
                if (on->view != -1)
                    vertex = true, glUniform4fv(on->view, 4, s.view[0]);
                if (on->light != -1)
                    vertex = true, glUniform4fv(on->light, 3, s.lamps[0]);
                if (on->hue != -1)
                    vertex = true, glUniform4fv(on->hue, 4, s.lights[0]);
            }
            if (d.joint && (!was || was->hold != d.hold)) {
                const Joint& s = f.joints[d.hold];
                vertex = true, glUniform4fv(on->bone, int(s.bones * gs::MeshJoints::kRows), s.row[0]);
                vertex = true, glUniform4fv(on->hue, 3, s.hue[0]), vertex = true, glUniform4fv(on->ambient, 1, s.ambient);
            }
            if (d.skin) {
                if (!was || was->hold != d.hold) {
                    const Skin& s = f.skins[d.hold];
                    vertex = true, glUniform4fv(on->bone, int(3 * s.bones), s.bone[0]);
                    vertex = true, glUniform4fv(on->light, 3, s.light[0]), vertex = true, glUniform4fv(on->hue, 3, s.colour[0]);
                    vertex = true, glUniform4fv(on->ambient, 1, s.ambient);
                    if (on->towards != -1)
                        vertex = true, glUniform4fv(on->towards, 1, s.towards);
                }
                if (on->power != -1 && (!was || was->power[0] != d.power[0] || was->power[1] != d.power[1]))
                    vertex = true, glUniform2f(on->power, d.power[0], d.power[1]);
            }
            if (on->map != -1 && (!was || !std::equal(d.map, d.map + 4, was->map)))
                vertex = true, glUniform4fv(on->map, 1, d.map);
        }
        stats.numbers += (vertex ? on->vertex_bytes : 0) + (fragment ? on->fragment_bytes : 0);
#ifdef __vita__
        if (timed) { // the chip's time for these few, and what they are
            const u32 k = u32(&d - f.draws.data());
            const bool same = group.n && group.target == d.target && group.mesh == d.mesh && group.skin == d.skin;
            if (!same || group.n == 24)
                tell();
            if (!group.n)
                group = {d.target, k, 0, 0, 0, 0, d.mesh, d.skin};
            group.n++, group.corners += d.count, group.blends += d.blend, group.tests += d.test != 1;
        }
#endif
#ifndef __vita__
        static const auto begin = reinterpret_cast<void (*)(unsigned, unsigned)>(eglGetProcAddress("glBeginQuery"));
        static const auto end = reinterpret_cast<void (*)(unsigned)>(eglGetProcAddress("glEndQuery"));
        static const auto result = reinterpret_cast<void (*)(unsigned, unsigned, unsigned*)>(eglGetProcAddress("glGetQueryObjectuiv"));
        constexpr unsigned kPassed = 0x8914, kResult = 0x8866; // SAMPLES_PASSED, QUERY_RESULT
        static unsigned query = 0;
        if (counts && !query)
            reinterpret_cast<void (*)(int, unsigned*)>(eglGetProcAddress("glGenQueries"))(1, &query);
        if (counts)
            begin(kPassed, query);
#endif
        if (d.mesh)
            glDrawElements(GL_TRIANGLES, int(d.count), GL_UNSIGNED_SHORT, reinterpret_cast<const void*>(uintptr_t(d.first) * 2));
        else
            glDrawArrays(GL_TRIANGLES, int(d.first), int(d.count));
#ifndef __vita__
        if (counts)
            end(kPassed), counts->push_back(0), result(query, kResult, &counts->back());
#endif
        if (one_by_one_)
            glFinish();
#ifdef __vita__
        if (beside) {
            const u32 at = sceKernelGetProcessTimeLow(), other = beside(), own = at - lap - std::min(at - lap, other - lap_beside);
            if (own > kStall)
                stats.stall_us += own, stats.stalls++;
            lap = at, lap_beside = other;
        }
#endif
        stats.draws++, stats.tests += d.test != 1;
        was = told = &d, on->last = &d, on->run = run_;
        if (d.lays && more_.fbo) {
            leave_out(0);
            lay(more_, more_box_);
            told = nullptr, clipped = ~0u, goes_on = true;
        }
    }
    if (small)
        leave_out(0), lay_small(*small, plan_.back() & kNext, plan_.back() & kNext);
    leave_out(0);
#ifdef __vita__
    if (timed)
        tell(), tell();
#endif
    if (failed)
        say("picture: %u draws without a program", failed);
    if (Target& t = targets_[f.shown]; t.fresh) { // nothing was drawn: black
        bind(t, false, false);
        glDisable(GL_SCISSOR_TEST);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        glClearColor(0, 0, 0, 1);
        glClear(GL_COLOR_BUFFER_BIT);
        t.fresh = false;
    }
    if (watch)
        note(targets_[f.shown].tex, f.number);
    show(targets_[f.shown].tex, f.shape, false, f.fade);
    if (static int told_missed = 0; stats.missed && told_missed < 20)
        told_missed++, say("picture %u: %u passes ask for a depth that was not kept", f.number, stats.missed);
}

void Screen::draw_pixels(const u32* px, int w, int h, float shape, bool cut, float dark) {
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, plain_);
    if (!px) {
    } else if (w != plain_w_ || h != plain_h_) {
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE), glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        plain_w_ = w, plain_h_ = h;
    } else {
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px);
    }
    const float fade[4] = {0, 0, 0, dark};
    show(plain_, shape, cut, fade);
}

} // namespace t4r
