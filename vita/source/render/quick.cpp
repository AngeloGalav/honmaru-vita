#include "quick.h"

#include <psp2/kernel/processmgr.h>

#include <algorithm>
#include <cstring>

#include "inside.h"

namespace t4r {

void say(const char* format, ...); // the port's log

namespace {
SceGxmBlendFactor factor(Draw::Factor f) {
    switch (f) {
    case Draw::kZero: return SCE_GXM_BLEND_FACTOR_ZERO;
    case Draw::kOne: return SCE_GXM_BLEND_FACTOR_ONE;
    case Draw::kSrcAlpha: return SCE_GXM_BLEND_FACTOR_SRC_ALPHA;
    case Draw::kLessSrcAlpha: return SCE_GXM_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    case Draw::kDstAlpha: return SCE_GXM_BLEND_FACTOR_DST_ALPHA;
    case Draw::kLessDstAlpha: return SCE_GXM_BLEND_FACTOR_ONE_MINUS_DST_ALPHA;
    default: return SCE_GXM_BLEND_FACTOR_DST_COLOR;
    }
}
struct Piece { // of a corner
    u32 offset;
    SceGxmAttributeFormat format;
    u8 count;
};
void number(std::vector<float>& to, const Quick::Program::Number& p, const float* from, u32 n) {
    std::memcpy(to.data() + p.at, from, std::min(n, p.room) * 4); // nothing where the program has none
}
} // namespace

bool Quick::make(Program& p, const Draw& d, const char* const* names) {
    p.tried = true;
    if (p.code[0].empty() || p.code[1].empty())
        return false;
    for (int k = 0; k < 2; k++) {
        if (const int e = sceGxmShaderPatcherRegisterProgram(inside_patcher(), p.text(k), &p.id[k]); e < 0) {
            say("picture: a program is not taken (%X)", unsigned(e));
            return false;
        }
        p.now[k].assign((sceGxmProgramGetDefaultUniformBufferSize(p.text(k)) + 3) / 4, 0);
    }
    // A corner's pieces, in the names' order: as Screen::draw() has them for vitaGL.
    std::vector<Piece> in;
    if (d.joint)
        in = {{0, SCE_GXM_ATTRIBUTE_FORMAT_F32, 4}, {16, SCE_GXM_ATTRIBUTE_FORMAT_F32, 4}, {32, SCE_GXM_ATTRIBUTE_FORMAT_S16N, 4}, {40, SCE_GXM_ATTRIBUTE_FORMAT_S16N, 4}, {56, SCE_GXM_ATTRIBUTE_FORMAT_U8, 4}, {48, SCE_GXM_ATTRIBUTE_FORMAT_F32, 2}},
        p.step = sizeof(gs::MeshPair);
    else if (d.skin)
        in = {{0, SCE_GXM_ATTRIBUTE_FORMAT_F32, 3}, {12, SCE_GXM_ATTRIBUTE_FORMAT_U8N, 4}, {32, SCE_GXM_ATTRIBUTE_FORMAT_F32, 3}, {44, SCE_GXM_ATTRIBUTE_FORMAT_U8, 4}, {48, SCE_GXM_ATTRIBUTE_FORMAT_F32, 4}, {16, SCE_GXM_ATTRIBUTE_FORMAT_F32, 3}},
        p.step = 2 * sizeof(gs::MeshCorner);
    else {
        in = {{0, SCE_GXM_ATTRIBUTE_FORMAT_F32, 3}, {12, SCE_GXM_ATTRIBUTE_FORMAT_U8N, 4}};
        if (d.kind == Draw::kSheet) {
            in.push_back({16, SCE_GXM_ATTRIBUTE_FORMAT_F32, 2}), in.push_back({24, SCE_GXM_ATTRIBUTE_FORMAT_U16N, 4});
        } else {
            if (d.kind != Draw::kPlain || d.mesh)
                in.push_back({16, SCE_GXM_ATTRIBUTE_FORMAT_F32, 3});
            if (d.shaded())
                in.push_back({28, SCE_GXM_ATTRIBUTE_FORMAT_S16N, 2});
            if (d.fog && !d.mesh)
                in.push_back({28, SCE_GXM_ATTRIBUTE_FORMAT_U8N, 4});
        }
    }
    // Each piece is a stream of its own: together, they came out wrong on a console (vita/build.sh).
    std::vector<SceGxmVertexAttribute> pieces;
    std::vector<SceGxmVertexStream> streams;
    for (size_t k = 0; names[k]; k++) {
        const SceGxmProgramParameter* const at = sceGxmProgramFindParameterByName(p.text(0), names[k]);
        if (!at)
            continue; // the program doesn't use it
        if (k >= in.size())
            return false;
        pieces.push_back({u16(streams.size()), 0, u8(in[k].format), in[k].count, u16(sceGxmProgramParameterGetResourceIndex(at))});
        streams.push_back({u16(p.step), SCE_GXM_INDEX_SOURCE_INDEX_16BIT});
        p.streams.push_back(in[k].offset);
    }
    if (const int e = sceGxmShaderPatcherCreateVertexProgram(inside_patcher(), p.id[0], pieces.data(), u32(pieces.size()), streams.data(), u32(streams.size()), &p.corners); e < 0) {
        say("picture: no program for the corners (%X)", unsigned(e));
        return false;
    }
    if (testing) {
        for (SceGxmVertexStream& s : streams)
            s.stride = 0;
        if (sceGxmShaderPatcherCreateVertexProgram(inside_patcher(), p.id[0], pieces.data(), u32(pieces.size()), streams.data(), u32(streams.size()), &p.still) < 0)
            p.still = nullptr;
    }
    static constexpr const char* kNames[Program::kVertexNumbers] = {"size", "tint", "row0", "row1", "row2", "row3", "lit", "map", "world", "view", "lamps", "lights", "joint", "bone", "light", "hue", "ambient", "towards", "power"};
    static constexpr const char* kPixelNames[Program::kPixelNumbers] = {"times", "more", "fog", "alphas"};
    const auto find = [&](int which, const char* name, Program::Number& to) {
        const SceGxmProgramParameter* const at = sceGxmProgramFindParameterByName(p.text(which), name);
        if (!at)
            return true;
        const u32 many = sceGxmProgramParameterGetArraySize(at), each = sceGxmProgramParameterGetComponentCount(at);
        to = {u32(sceGxmProgramParameterGetResourceIndex(at)), many * each};
        return sceGxmProgramParameterGetType(at) == SCE_GXM_PARAMETER_TYPE_F32 && (many == 1 || each == 4) && to.at + to.room <= p.now[which].size();
    };
    for (int k = 0; k < int(Program::kVertexNumbers) + int(Program::kPixelNumbers); k++) {
        const bool corners = k < Program::kVertexNumbers;
        const char* const name = corners ? kNames[k] : kPixelNames[k - Program::kVertexNumbers];
        if (!find(!corners, name, corners ? p.number[k] : p.pixel_number[k - Program::kVertexNumbers])) {
            say("picture: %s is not where it was looked for", name);
            return false;
        }
    }
    if (const SceGxmProgramParameter* const picture = sceGxmProgramFindParameterByName(p.text(1), "picture"))
        p.unit = int(sceGxmProgramParameterGetResourceIndex(picture));
    return p.works = true;
}

SceGxmFragmentProgram* Quick::pixels(Program& p, const Draw& d) {
    const u32 key = d.mask | (d.blend ? 16u | u32(d.subtract) << 5 | u32(d.src) << 8 | u32(d.dst) << 12 : 0u);
    for (const auto& [k, made] : p.pixels)
        if (k == key)
            return made;
    SceGxmBlendInfo how = {};
    how.colorMask = u8((d.mask & 1 ? SCE_GXM_COLOR_MASK_R : 0) | (d.mask & 2 ? SCE_GXM_COLOR_MASK_G : 0) | (d.mask & 4 ? SCE_GXM_COLOR_MASK_B : 0) | (d.mask & 8 ? SCE_GXM_COLOR_MASK_A : 0));
    how.colorFunc = !d.blend ? SCE_GXM_BLEND_FUNC_NONE : d.subtract ? SCE_GXM_BLEND_FUNC_REVERSE_SUBTRACT : SCE_GXM_BLEND_FUNC_ADD;
    how.alphaFunc = d.blend ? SCE_GXM_BLEND_FUNC_ADD : SCE_GXM_BLEND_FUNC_NONE;
    how.colorSrc = d.blend ? factor(d.src) : SCE_GXM_BLEND_FACTOR_ONE, how.colorDst = d.blend ? factor(d.dst) : SCE_GXM_BLEND_FACTOR_ZERO;
    how.alphaSrc = SCE_GXM_BLEND_FACTOR_ONE, how.alphaDst = SCE_GXM_BLEND_FACTOR_ZERO;
    SceGxmFragmentProgram* made = nullptr;
    if (const int e = sceGxmShaderPatcherCreateFragmentProgram(inside_patcher(), p.id[1], SCE_GXM_OUTPUT_REGISTER_FORMAT_UCHAR4, inside_samples(), &how, p.text(0), &made); e < 0)
        say("picture: no program for the pixels (%X)", unsigned(e)), made = nullptr;
    p.pixels.emplace_back(key, made); // null too: not asked for again
    return made;
}

u32 Quick::clock() { return sceKernelGetProcessTimeLow(); }

bool Quick::draw(const Frame& f, const Draw& d, Program& p, const char* const* names, const TargetSize& on, unsigned texture, const void* corners) {
    part(kBefore);
    if (!p.tried)
        make(p, d, names);
    if (!p.works || (!d.mesh && d.count > 0xC000)) // the room of vitaGL's own order
        return false;
    SceGxmFragmentProgram* const pixels = this->pixels(p, d);
    if (!pixels)
        return false;
    if (!was_ || inside_waits())
        inside_ready(), was_ = nullptr, on_ = nullptr, tiled_ = false;
    SceGxmContext* const to = inside_context();
    const bool other = on_ != &p;
    if (other)
        sceGxmSetVertexProgram(to, still && p.still ? p.still : p.corners);
    if (other || put_ != pixels)
        sceGxmSetFragmentProgram(to, pixels), put_ = pixels;
    part(kPrograms);
    if (other || from_ != corners) {
        for (size_t k = 0; k < p.streams.size(); k++)
            sceGxmSetVertexStream(to, u32(k), static_cast<const u8*>(corners) + p.streams[k]);
        from_ = corners;
    }
    if (p.unit >= 0) {
        const SceGxmTexture* const t = inside_texture(texture);
        if (other || texture_ != texture || std::memcmp(words_, t, sizeof words_) != 0)
            sceGxmSetFragmentTexture(to, u32(p.unit), t), texture_ = texture, std::memcpy(words_, t, sizeof words_);
    }
    part(kSources);
    const Draw* const was = other ? nullptr : was_;
    using P = Program;
    if (std::vector<float>& n = p.now[0]; !n.empty()) {
        const bool place = !was || was->target != d.target || was->place != d.place, hold = !was || was->hold != d.hold;
        const bool map = !was || !std::equal(d.map, d.map + 4, was->map), power = d.skin && (!was || was->power[0] != d.power[0] || was->power[1] != d.power[1]);
        if (!was) {
            const float size[2] = {2.0f / float(on.w), 2.0f / float(on.h)};
            number(n, p.number[P::kSize], size, 2), number(n, p.number[P::kTint], p.tint, 4);
        }
        if (d.mesh && place) {
            const Place& at = f.places[d.place];
            for (int k = 0; k < 4; k++)
                number(n, p.number[P::kRow0 + k], at.row[k], 4);
            number(n, p.number[P::kLit], at.lit, 4);
        }
        if (d.mesh && map)
            number(n, p.number[P::kMap], d.map, 4);
        if (!hold) {
            // as they were
        } else if (d.shaded()) {
            const Lamps& s = f.lamps[d.hold];
            number(n, p.number[P::kWorld], s.world[0], 16), number(n, p.number[P::kView], s.view[0], 16);
            number(n, p.number[P::kLamps], s.lamps[0], 12), number(n, p.number[P::kLights], s.lights[0], 16);
        } else if (d.joint) {
            const Joint& s = f.joints[d.hold];
            number(n, p.number[P::kJoint], s.row[0], s.bones * gs::MeshJoints::kRows * 4);
            number(n, p.number[P::kHue], s.hue[0], 12), number(n, p.number[P::kAmbient], s.ambient, 4);
        } else if (d.skin) {
            const Skin& s = f.skins[d.hold];
            number(n, p.number[P::kBone], s.bone[0], 12 * s.bones), number(n, p.number[P::kLight], s.light[0], 12), number(n, p.number[P::kHue], s.colour[0], 12);
            number(n, p.number[P::kAmbient], s.ambient, 4), number(n, p.number[P::kTowards], s.towards, 4);
        }
        if (power)
            number(n, p.number[P::kPower], d.power, 2);
        if (!was || (d.mesh && (place || hold || map || power)))
            std::memcpy(inside_vertex_numbers(u32(n.size() * 4)), n.data(), n.size() * 4);
    }
    if (std::vector<float>& n = p.now[1]; !n.empty() && (!was || was->times[0] != d.times[0] || was->times[1] != d.times[1] || was->ref != d.ref || was->fix != d.fix ||
                                                         !std::equal(d.fog_colour, d.fog_colour + 3, was->fog_colour) || !std::equal(d.alphas, d.alphas + 2, was->alphas))) {
        const float more[2] = {d.ref, d.fix};
        number(n, p.pixel_number[P::kTimes], d.times, 2), number(n, p.pixel_number[P::kMore], more, 2), number(n, p.pixel_number[P::kFog], d.fog_colour, 3), number(n, p.pixel_number[P::kAlphas], d.alphas, 2);
        std::memcpy(inside_fragment_numbers(u32(n.size() * 4)), n.data(), n.size() * 4);
    }
    part(kNumbers);
    if (d.within && tiles) // nothing of it falls outside: the tiles are enough, and cost nothing
        inside_tiles(d.clip[0], d.clip[1], d.clip[2], d.clip[3]), tiled_ = true;
    else if (tiled_)
        inside_all_tiles(), tiled_ = false;
    part(kTiles);
    sceGxmDraw(to, SCE_GXM_PRIMITIVE_TRIANGLES, SCE_GXM_INDEX_FORMAT_U16, d.mesh ? f.order + d.first : inside_order(), d.count);
    part(kGiven);
    was_ = &d, on_ = &p;
    return true;
}

void Quick::end() {
    if (tiled_)
        inside_all_tiles(), tiled_ = false;
    inside_done(), lost();
}

} // namespace t4r
