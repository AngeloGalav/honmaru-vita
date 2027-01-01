#include "render/recorder.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "gs/pack.h"
#include "gs/scene.h"
#include "scene/canvas.h"

#ifdef __ARM_NEON
#include <arm_neon.h>
#endif

namespace t4r {

namespace {
constexpr size_t kTexturesMost = 33u << 20; // bytes of textures kept before the oldest go: what the video memory has beside a fight's targets
constexpr u32 kStrip = 342; // places in one
constexpr float kOf128 = 255.0f / 128;

u64 mix(u64 a, u64 b) {
    a = (a ^ b) * 0x9E3779B97F4A7C15ull;
    return a ^ a >> 32;
}

// The GS's (A - B) * C + D as the chip's factors, and what the colour is multiplied by before: `times`. C is up to two for the
// colour drawn, and up to one for the picture under it, but for `lift` (docs/specs/gs_gpu.md of honmaru).
void blend_of(const gs::DrawState& d, Draw& o) {
    const u32 a = d.ba, b = d.bb, c = d.bc, e = d.bd;
    const int with_k = (a == 0) - (b == 0), alone = e == 0;   // of the colour drawn
    const int under_k = (a == 1) - (b == 1), under = e == 1; // of the picture
    const float fix = float(d.fix) / 128;
    o.blend = true, o.fix = std::min(fix, 1.0f);
    o.subtract = with_k < 0 && !alone;
    // A colour less some of itself is a positive factor, and a colour taken away is the subtraction's.
    const float sign = o.subtract ? -1.0f : 1.0f;
    if (c == 2) {
        o.times[0] = std::max(0.0f, sign * (float(alone) + float(with_k) * fix)), o.times[1] = 0;
        o.src = Draw::kOne;
    } else if (c == 0) {
        o.times[0] = float(alone), o.times[1] = sign * float(with_k);
        o.src = Draw::kOne;
    } else {
        // times the picture's alpha: a factor of the chip's. (A colour and some of it: the one that has it all is near enough.)
        o.times[0] = 1, o.times[1] = 0;
        o.src = with_k == 0 ? (alone ? Draw::kOne : Draw::kZero) : with_k > 0 ? Draw::kDstAlpha : alone ? Draw::kLessDstAlpha : Draw::kDstAlpha;
    }
    if (with_k == 0 && !alone)
        o.src = Draw::kZero;
    const bool k_of_picture = c == 1;
    if (under_k == 0) {
        o.dst = under ? Draw::kOne : Draw::kZero;
    } else if (under_k < 0) {
        o.dst = !under ? Draw::kZero : k_of_picture ? Draw::kLessDstAlpha : Draw::kLessSrcAlpha;
    } else if (under) { // the picture and some more of it
        if (k_of_picture)
            o.dst = Draw::kOne; // no factor for it
        else if (with_k == 0 && !alone)
            o.dst = Draw::kOne, o.src = Draw::kDstColour, o.lift = true, o.times[0] = c == 2 ? fix : 0, o.times[1] = c == 2 ? 0 : 1;
        else
            o.dst = Draw::kOne;
    } else if (!k_of_picture && with_k == 0 && !alone) { // the picture times up to two: what is over one comes from the colour's side
        o.lift = true, o.src = Draw::kDstColour, o.dst = Draw::kSrcAlpha, o.times[0] = c == 2 ? fix - 1 : -1, o.times[1] = c == 2 ? 0 : 1;
    } else {
        o.dst = k_of_picture ? Draw::kDstAlpha : Draw::kSrcAlpha;
    }
    if (c == 2 && (o.dst == Draw::kSrcAlpha || o.dst == Draw::kLessSrcAlpha))
        o.fixed_alpha = true;
}
} // namespace

bool Draw::same(const Draw& o) const {
    return mesh == o.mesh && (!mesh || (backdrop == o.backdrop && away == o.away && place == o.place && part == o.part && std::equal(map, map + 4, o.map) && skin == o.skin && (skin == o.skin && joint == o.joint && (!(joint || shaded()) || hold == o.hold) && flat == o.flat && env == o.env && thrown == o.thrown && lamp == o.lamp) && (!skin || (mirror == o.mirror && shine == o.shine && hold == o.hold && power[0] == o.power[0] && power[1] == o.power[1])))) && kind == o.kind && texture == o.texture && source == o.source && target == o.target && tfx == o.tfx && own_alpha == o.own_alpha && fog == o.fog && test == o.test && half == o.half &&
           fixed_alpha == o.fixed_alpha && lift == o.lift && blend == o.blend && subtract == o.subtract && linear == o.linear && src == o.src && dst == o.dst && mask == o.mask &&
           depth == o.depth && depth_write == o.depth_write && wrap == o.wrap && copy == o.copy && (!copy || o.again) && std::equal(clip, clip + 4, o.clip) && times[0] == o.times[0] && times[1] == o.times[1] &&
           ref == o.ref && fix == o.fix && alphas[0] == o.alphas[0] && alphas[1] == o.alphas[1] && std::equal(fog_colour, fog_colour + 3, o.fog_colour);
}

void Recorder::begin(Frame& to) {
    to_ = &to;
    to.number = ++number_;
    to.used = 0, to.order_used = to.order_from, to.stats = {}, last_n_ = 0;
    to.draws.clear(), to.places.clear(), to.skins.clear(), to.joints.clear(), to.lamps.clear(), surfaces_used_ = 0, casts_.assign(targets_.size(), {}), joint_id_ = lamps_id_ = ~0u, to.made.clear(), to.dropped.clear();
    const float x = float(std::lround(float(look.height) * look.shape)) / 640, y = float(look.height) / 448;
    if (x != scale_x_ || y != scale_y_) {
        scale_x_ = x, scale_y_ = y;
        mid_x_ = look.height == 544 ? 0.5f : 0.4375f, mid_y_ = mid_x_;
        targets_.clear(), epoch_++, straight_ = kNoSlot; // made again at the new size
    }
    moved_ = 0, last_put_ = 0;
    moving_.clear(), moving_used_ = 0;
    if (meshes.moving)
        meshes.order[meshes.moving].clear();
    if (look.filter != now_filter_)
        now_filter_ = look.filter, epoch_++;
    if (look.half_textures != now_half_) {
        now_half_ = look.half_textures;
        for (u16 s = 0; s < kept_.size(); s++)
            if (kept_[s].used)
                to.dropped.push_back(s), free_.push_back(s), kept_[s] = {};
        by_key_.clear(), bytes_ = 0, epoch_++;
    }
    if (targets_.empty()) { // A fight's too, from the first picture on: the video memory has room then. In a fight's first picture it may have none, and
                            // a target in the main memory costs the chip some 30 ms a picture for as long as it is there.
        for (const u32 key : {Canvas::kScreen, Canvas::kScreen + 2})
            target(key, 640, 448, false);
        target(0, 640, 448, true);
        for (const u32 key : {0x1DBu, 0x1001DBu}) // the shadows
            target(key, 256, 512, false);
    }
    make_room();
    copied_ = nullptr, measured_ = 0;
    target(Canvas::kScreen + 2 * u32(turn_), 640, 448, false);
    for (TargetSize& t : targets_)
        t.wipe = t.key == Canvas::kScreen + 2 * u32(turn_);
}

// The textures not used for longest go when there are too many; those of the last frames may still be on their way to the chip.
void Recorder::make_room() {
    if (bytes_ > kTexturesMost) {
        std::vector<std::pair<int, u16>> old;
        for (u16 s = 0; s < kept_.size(); s++)
            if (kept_[s].used && kept_[s].last < number_ - 3)
                old.push_back({kept_[s].last, s});
        std::sort(old.begin(), old.end());
        epoch_++;
        for (const auto& [last, s] : old) {
            if (bytes_ < kTexturesMost * 3 / 4)
                break;
            bytes_ -= kept_[s].bytes;
            by_key_.erase(kept_[s].key);
            kept_[s] = {};
            free_.push_back(s), to_->dropped.push_back(s);
        }
    }
    if (areas_.size() > 4096)
        areas_.erase_if([&](const Area& a) { return a.seen < number_ - 600; });
    if (indices_.size() > 4096)
        std::erase_if(indices_, [&](const auto& e) { return e.second.last < number_ - 600; });
}

u16 Recorder::target(u32 key, int w, int h, bool depth) {
    const int pw = std::max(1, int(across(float(w)) + 0.5f)), ph = std::max(1, int(down(float(h)) + 0.5f));
    for (u16 k = 0; k < targets_.size(); k++)
        if (TargetSize& t = targets_[k]; t.key == key) {
            epoch_ += pw > t.w || ph > t.h;
            t.w = std::max(t.w, pw), t.h = std::max(t.h, ph), t.depth |= depth;
            return k;
        }
    epoch_++;
    targets_.push_back({key, pw, ph, depth, false});
    return u16(targets_.size() - 1);
}

void Recorder::prepare(const std::shared_ptr<const gs::Texture>& tex, const std::shared_ptr<const std::array<u32, 256>>& pal) {
    if (tex && !tex->drawn && (tex->idx.empty() || pal))
        texture(tex, pal, false);
}

u16 Recorder::texture(const std::shared_ptr<const gs::Texture>& tex, const std::shared_ptr<const std::array<u32, 256>>& pal, bool smooth) {
    const gs::Texture& t = *tex;
    if (t.w <= 0 || t.h <= 0 || t.w > 2048 || t.h > 2048)
        return kNoSlot;
    // The palette is held, so its address is its own. Each has bits of its own: over each other, two textures with their palettes could meet, and the older one
    // was drawn for the newer (found by the core's agent, 2026-12-28).
    const auto at = reinterpret_cast<uintptr_t>(t.idx.empty() ? nullptr : pal.get());
    u64 key = 0;
    if constexpr (sizeof at == 4)
        key = (u64(t.id) << 32 | at) * 0x9E3779B97F4A7C15ull, key ^= key >> 32; // no two can meet
    else
        key = mix(mix(1, t.id), at);
    if (const auto it = by_key_.find(key); it != by_key_.end()) {
        kept_[it->second].last = number_;
        return it->second;
    }
    Kept k{tex, t.idx.empty() ? nullptr : pal, key, 0, number_, 255, 0, false, true};
    const auto alpha = [&](u32 c) { k.low = std::min(k.low, u8(c >> 24)), k.high = std::max(k.high, u8(c >> 24)); };
    if (!t.idx.empty()) {
        const auto [in, first] = indices_.try_emplace(t.id);
        if (first)
            for (const u8 i : t.idx)
                in->second.bits[i >> 6] |= u64(1) << (i & 63);
        in->second.last = number_;
        for (u32 i = 0; i < 256; i++)
            if (in->second.bits[i >> 6] >> (i & 63) & 1)
                alpha((*pal)[i]);
    } else if (t.packed) {
        k.low = t.packed->low, k.high = t.packed->high;
    } else if (t.opaque) { // a film's picture: not looked through
        k.low = k.high = 255;
    } else {
        for (const u32 c : t.rgba)
            alpha(c);
    }
    if (t.cut >= 0) { // one made of several says it itself
        k.cut = t.cut != 0;
    } else if (k.low <= 2 && k.high >= 128 && !t.opaque && !t.blocks) {
        static thread_local std::vector<u8> kinds; // gs::Texture::cut_out's, a texel each
        const auto kind = [](u32 c) { return u8(c >> 24 <= 2 ? 0 : c >> 24 >= 128 ? 2 : 1); };
        kinds.assign(size_t(t.w) * size_t(t.h), 0);
        if (t.packed) { // the first level's blocks, row by row
            const size_t across = size_t(t.w + 3) / 4, down = size_t(t.h + 3) / 4;
            for (size_t b = 0; b < across * down; b++) {
                u32 texels[16];
                gs::unpack_block({t.packed->blocks[2 * b], t.packed->blocks[2 * b + 1]}, texels);
                for (size_t i = 0; i < 16; i++)
                    if (const size_t x = b % across * 4 + i % 4, y = b / across * 4 + i / 4; x < size_t(t.w) && y < size_t(t.h))
                        kinds[y * size_t(t.w) + x] = kind(texels[i]);
            }
        } else {
            for (size_t i = 0; i < kinds.size(); i++)
                kinds[i] = kind(t.idx.empty() ? t.rgba[i] : (*pal)[t.idx[i]]);
        }
        k.cut = gs::Texture::cut_out(kinds, t.w, t.h);
    }
    const bool half = now_half_ && t.w >= 64 && t.h >= 64 && !smooth && !t.blocks && !t.packed;
    k.bytes = t.packed ? t.packed->blocks.size() * 8 : t.blocks ? size_t(t.w) * size_t(t.h) / 2 : size_t(t.w) * size_t(t.h) * 4 >> (half ? 2 : 0);
    bytes_ += k.bytes, to_->stats.texels += u32(k.bytes / 4);
    u16 slot;
    if (free_.empty())
        slot = u16(kept_.size()), kept_.emplace_back();
    else
        slot = free_.back(), free_.pop_back();
    to_->made.push_back({slot, k.tex, k.pal, half, smooth});
    kept_[slot] = std::move(k);
    by_key_[key] = slot;
    return slot;
}

// What a draw of these alphas is to the chip, but for its corners. False: nothing.
bool Recorder::ready(const gs::DrawState& d, int low, int high, Ready& r) {
    Draw& o = r.draw;
    const auto key_of = [&](u32 page) { return page == Canvas::kScreen ? page + 2 * u32(turn_) : page; };
    const u32 colour = key_of(d.fb->page);
    o.target = target(colour, int(d.fb->width) * 64, d.fb->rows, d.zb != nullptr);

    // s and t to the texture's: times the one, less q times the other.
    auto& [su, sv, ou, ov, limit_u, limit_v] = r.map;
    if (d.tme) {
        const gs::Texture& t = *d.tex;
        o.kind = Draw::kPicture;
        o.tfx = u8(d.tfx), o.own_alpha = d.tcc;
        bool shift = false; // the nearest texel's middle where the GS has its pixels
        if (t.drawn) {
            int w = 0, h = 0;
            for (u16 k = 0; k < targets_.size(); k++)
                if (targets_[k].key == t.page)
                    o.source = k, w = targets_[k].w, h = targets_[k].h;
            if (o.source == kNoSlot)
                return false;
            o.copy = o.source == o.target;
            o.linear = d.linear || d.copy;
            su = d.tw * scale_x_ / float(w), sv = d.th * scale_y_ / float(h);
            o.half = t.psm == 0x02 || t.psm == 0x0A;
            o.alphas[0] = float(t.ta0) / 128, o.alphas[1] = float(t.ta1) / 128;
            low = 0, high = 255;
            if (d.copy)
                o.tfx = 1, o.own_alpha = false;
        } else {
            o.texture = texture(d.tex, d.pal, d.smooth), o.gs_alpha = d.tcc;
            if (o.texture == kNoSlot)
                return false;
            const Kept& k = kept_[o.texture];
            o.linear = look.filter == Look::kSharp ? false : d.linear || (look.filter == Look::kSmooth && d.smooth);
            shift = o.linear && !d.linear;
            if (d.tcc) {
                const int tl = k.low, th = k.high;
                low = d.tfx == 0 ? std::min(255, tl * low >> 7) : d.tfx == 2 ? std::min(255, tl + low) : tl;
                high = d.tfx == 0 ? std::min(255, th * high >> 7) : d.tfx == 2 ? std::min(255, th + high) : th;
            }
            su = d.tw / float(t.w), sv = d.th / float(t.h);
            ou = (float(t.x0) - (shift ? 0.5f : 0)) / float(t.w), ov = (float(t.y0) - (shift ? 0.5f : 0)) / float(t.h);
            limit_u = 1 / float(t.w), limit_v = 1 / float(t.h);
            o.wrap = u8((d.u.mode == 0 || d.u.mode == 3 ? 1 : 0) | (d.v.mode == 0 || d.v.mode == 3 ? 2 : 0));
        }
    }
    if (d.fge) {
        o.fog = true;
        for (int k = 0; k < 3; k++)
            o.fog_colour[k] = float(d.fog[k]) / 255;
    }
    if (d.abe) {
        // Mostly the picture under what covers it: nothing to blend when all of that is whole.
        const bool over = d.ba == 0 && d.bb == 1 && d.bd == 1;
        if (!(over && ((d.bc == 0 && low == 128 && high == 128) || (d.bc == 2 && d.fix == 128))))
            blend_of(d, o);
    }
    if (d.zb && (d.ztst != 1 || d.zwrite))
        o.depth = u8(d.ztst), o.depth_write = d.zwrite;

    // The alpha test: what passes and what fails are written differently, in two draws when there can be both.
    bool &passes = r.passes = true, &fails = r.fails = false;
    if (d.ate) {
        const int ref = int(d.aref);
        const auto range = [&](bool all, bool none) { passes = !none, fails = !all; };
        switch (d.atst) {
        case 0: range(false, true); break;
        case 1: break;
        case 2: range(high < ref, low >= ref); break;
        case 3: range(high <= ref, low > ref); break;
        case 4: range(low == ref && high == ref, low > ref || high < ref); break;
        case 5: range(low >= ref, high < ref); break;
        case 6: range(low > ref, high <= ref); break;
        default: range(low > ref || high < ref, low == ref && high == ref); break;
        }
    }
    r.mask = u8(((d.fbmsk & 0xF8) != 0xF8 ? 1 : 0) | ((d.fbmsk & 0xF800) != 0xF800 ? 2 : 0) | ((d.fbmsk & 0xF80000) != 0xF80000 ? 4 : 0) | ((d.fbmsk >> 31) == 0 && !d.fb24 ? 8 : 0));

    // The clip.
    const TargetSize& on = targets_[o.target];
    const bool whole = d.x0 <= 0 && d.x1 >= 639;
    const int cx0 = whole ? 0 : std::max(0, int(across(float(d.x0) * d.narrow + d.aside) + 0.5f)), cy0 = std::max(0, int(down(float(d.y0)) + 0.5f));
    const int cx1 = whole ? on.w : std::min(on.w, int(across(float(d.x1 + 1) * d.narrow + d.aside) + 0.5f)), cy1 = std::min(on.h, int(down(float(d.y1 + 1)) + 0.5f));
    if (cx1 <= cx0 || cy1 <= cy0)
        return false;
    o.clip[0] = s16(cx0), o.clip[1] = s16(cy0), o.clip[2] = s16(cx1 - cx0), o.clip[3] = s16(cy1 - cy0);
    return true;
}

const Recorder::Ready* Recorder::noted(const gs::DrawState& d, int low, int high) {
    if (noted_.size() > 12000)
        noted_.clear(), noted_since_++;
    if (d.noted >> 32 != noted_since_) {
        d.noted = u64(noted_since_) << 32 | u32(noted_.size());
        noted_.emplace_back().epoch = 0;
    }
    Noted& n = noted_[u32(d.noted)];
    if (n.epoch != epoch_ || n.low != low || n.high != high) {
        n.ready = {};
        n.draws = ready(d, low, high, n.ready);
        n.low = low, n.high = high;
        // What is drawn to or from the picture that is being made changes with the turn.
        n.epoch = d.fb->page >= Canvas::kScreen || (d.tex && d.tex->drawn) ? 0 : epoch_;
    } else if (n.ready.draw.texture != kNoSlot) {
        kept_[n.ready.draw.texture].last = number_;
    }
    return n.draws ? &n.ready : nullptr;
}

void Recorder::snap() {
    const float scale[2] = {scale_x_, scale_y_};
    for (int k = 0; k < 2; k++)
        if (snapped_[k] != scale[k] || snaps_[k].empty()) {
            snapped_[k] = scale[k], snaps_[k].resize(kSnaps);
            for (int n = 0; n < kSnaps; n++) {
                Snap& s = snaps_[k][size_t(n)];
                s.at = std::floor(float(n + kSnapFrom) * scale[k] + 0.5f), s.back = s.at / scale[k] - 0.5f;
            }
        }
}

void Recorder::paint(const gs::DrawState& d, std::span<const gs::Prim> prims) { shapes(d, prims); }

namespace {
// The scene's corners as the shapes that paint() has: made one at a time as they are looked at, and only what is looked at.
struct FlatShapes {
    struct Shape {
        u8 kind;
        bool flat;
        gs::Vertex v[3];
    };
    const gs::Painter::Flats& f;
    std::span<const u32> kept; // the first corners of those there are to draw
    size_t size() const { return kept.size(); }
    bool empty() const { return kept.empty(); }
    __attribute__((always_inline)) Shape operator[](size_t k) const {
        const gs::FlatCorner* const from = &f.corners[kept[k]];
        __builtin_prefetch(from + 6);
        Shape s;
        s.kind = f.sprites, s.flat = f.flat;
        for (int i = 0; i < (f.sprites ? 2 : 3); i++) {
            s.v[i].x = from[i].x - f.ox, s.v[i].y = from[i].y - f.oy, s.v[i].z = from[i].z;
            std::memcpy(s.v[i].rgba, &from[i].rgba, 4);
            s.v[i].s = from[i].s, s.v[i].t = from[i].t, s.v[i].q = from[i].q;
        }
        return s;
    }
};
} // namespace

bool Recorder::flats(const gs::DrawState& d, const Flats& f) {
    if (!to_ || !d.fb || d.ztst == 0)
        return true;
    // Those with nothing in the scissor, or no pixel at all, are left out, as the core does for paint().
    const s32 left = d.x0 * 16 + f.ox, right = d.x1 * 16 + 15 + f.ox, top = d.y0 * 16 + f.oy, bottom = d.y1 * 16 + 15 + f.oy;
    const size_t n = f.sprites ? 2 : 3;
    flat_kept_.clear();
    for (size_t k = 0; k + n <= f.corners.size(); k += n) {
        const gs::FlatCorner* const c = &f.corners[k];
        s32 x0 = std::min(c[0].x, c[1].x), x1 = std::max(c[0].x, c[1].x), y0 = std::min(c[0].y, c[1].y), y1 = std::max(c[0].y, c[1].y);
        if (n == 3)
            x0 = std::min(x0, c[2].x), x1 = std::max(x1, c[2].x), y0 = std::min(y0, c[2].y), y1 = std::max(y1, c[2].y);
        if (x1 < left || x0 > right || y1 < top || y0 > bottom)
            continue;
        if (n == 3 && s64(c[1].x - c[0].x) * (c[2].y - c[0].y) == s64(c[2].x - c[0].x) * (c[1].y - c[0].y))
            continue;
        flat_kept_.push_back(u32(k));
    }
    shapes(d, FlatShapes{f, flat_kept_});
    return true;
}

template <class Shapes> void Recorder::shapes(const gs::DrawState& d, const Shapes& prims) {
    if (!to_ || prims.empty() || !d.fb || d.ztst == 0)
        return;
    Frame& f = *to_;
    f.stats.prims += u32(prims.size());
    int low = 255, high = 0; // the alphas there can be, for the tests that never or always hold
    for (size_t at = 0; at < prims.size(); at++) {
        const auto& p = prims[at];
        const int n = p.kind == 0 ? 3 : p.kind == 3 ? 1 : 2;
        for (int k = p.flat ? n - 1 : 0; k < n; k++)
            low = std::min(low, int(p.v[k].rgba[3])), high = std::max(high, int(p.v[k].rgba[3]));
    }
    Ready r;
    if (!ready(d, low, high, r))
        return;
    Draw& o = r.draw;
    const auto [su, sv, ou, ov, limit_u, limit_v] = r.map;

    // The corners.
    const u32 first = f.used, most = u32(prims.size()) * 6;
    if (first + most > f.room) {
        f.stats.lost += u32(prims.size());
        return;
    }
    Corner* const made = corners_for(most);
    Corner* to = made;
    const float per_z = d.zmax == 0xFFFF ? 1 / 65536.0f : d.zmax == 0xFFFFFF ? 1 / 16777216.0f : 1 / 4294967296.0f;
    const float px = scale_x_ / 16 * d.narrow, ax = d.aside * scale_x_ + mid_x_, py = scale_y_ / 16;
    const u32 zmax = d.zmax;
    if (prims[0].kind == 0) {
        for (size_t at = 0; at < prims.size(); at++) {
            const auto& p = prims[at];
            if (p.kind != 0)
                continue;
            for (int k = 0; k < 3; k++, to++) {
                const gs::Vertex& v = p.v[k];
                Corner c;
                c.x = float(v.x) * px + ax, c.y = float(v.y) * py + mid_y_, c.z = float(std::min(v.z, zmax)) * per_z;
                std::memcpy(&c.rgba, p.flat ? p.v[2].rgba : v.rgba, 4);
                c.s = v.s * su - v.q * ou, c.t = v.t * sv - v.q * ov, c.q = v.q;
                c.fog = v.fog;
                *to = c;
            }
        }
    } else if (prims[0].kind >= 2) { // lines and points, a GS pixel wide
        for (size_t at = 0; at < prims.size(); at++) {
            const auto& p = prims[at];
            const gs::Vertex &a = p.v[0], &b = p.kind == 3 ? p.v[0] : p.v[1];
            const float dx = float(b.x - a.x), dy = float(b.y - a.y), len = std::max(1.0f, std::sqrt(dx * dx + dy * dy)), nx = -dy / len * 8, ny = dx / len * 8;
            const auto put = [&](const gs::Vertex& v, float ex, float ey) {
                Corner c;
                c.x = (float(v.x) + ex) * px + ax, c.y = (float(v.y) + ey) * py + mid_y_, c.z = float(std::min(v.z, zmax)) * per_z;
                std::memcpy(&c.rgba, p.flat ? b.rgba : v.rgba, 4);
                c.s = v.s * su - v.q * ou, c.t = v.t * sv - v.q * ov, c.q = v.q;
                c.fog = v.fog;
                *to++ = c;
            };
            if (p.kind == 3)
                put(a, -8, -8), put(a, 8, -8), put(a, -8, 8), put(a, -8, 8), put(a, 8, -8), put(a, 8, 8);
            else
                put(a, nx, ny), put(b, nx, ny), put(a, -nx, -ny), put(a, -nx, -ny), put(b, nx, ny), put(b, -nx, -ny);
        }
    } else {
        // A sprite covers whole GS pixels, and its texture's coordinates stay within those the GS would reach.
        // Clouds and sparks have a whole small picture each: nothing lies beside it to keep out, and without limits the chip fetches its texels
        // before the program runs. The fog of stage 6 is ten such layers over the whole picture.
        const auto whole = [&](const auto& p) {
            const gs::Vertex &a = p.v[0], &b = p.v[1];
            const float qa = a.q == 0 ? 1 : 1 / a.q, qb = b.q == 0 ? 1 : 1 / b.q;
            const auto all = [](float x, float y, float texel) { return std::min(x, y) <= texel && std::max(x, y) >= 1 - texel && std::min(x, y) > -texel && std::max(x, y) < 1 + texel; };
            return p.kind != 1 || (all(a.s * qa * su - ou, b.s * qb * su - ou, limit_u) && all(a.t * qa * sv - ov, b.t * qb * sv - ov, limit_v));
        };
        const bool effect = o.linear && o.blend && o.depth && !o.wrap && !d.smooth && limit_u > 0 && limit_v > 0;
        // One after the other they mostly have the same part of the texture. (Compared as whole numbers: a comparison of floats holds the A9 up.)
        const auto all_whole = [&] {
            int kind = -1; // of the one before, and its places in the texture
            float was[2][3] = {};
            static_assert(offsetof(gs::Vertex, q) == offsetof(gs::Vertex, s) + 8);
            for (size_t at = 0; at < prims.size(); at++) {
                const auto& p = prims[at];
                if (p.kind == kind && !std::memcmp(&p.v[0].s, was[0], 12) && !std::memcmp(&p.v[1].s, was[1], 12))
                    continue;
                if (!whole(p))
                    return false;
                kind = p.kind, std::memcpy(was[0], &p.v[0].s, 12), std::memcpy(was[1], &p.v[1].s, 12);
            }
            return true;
        };
        const bool sheet = o.kind == Draw::kPicture && o.texture != kNoSlot && !(effect && all_whole());
        if (sheet)
            o.kind = Draw::kSheet;
        const bool snaps = d.narrow == 1 && d.aside == 0;
        if (snaps)
            snap();
        int least[2] = {kSnaps, kSnaps}, most_n[2] = {-1, -1}; // the places in snaps_ of all of them
        bool all_snap = snaps;
        for (size_t at = 0; at < prims.size(); at++) {
            const auto& p = prims[at];
            const gs::Vertex &a = p.v[0], &b = p.v[1];
            if (p.kind != 1 || a.x == b.x || a.y == b.y)
                continue;
            if constexpr (std::is_same_v<Shapes, std::span<const gs::Prim>>)
                __builtin_prefetch(&p + 3), __builtin_prefetch(reinterpret_cast<const char*>(&p + 3) + 64);
            u32 qs[2];
            std::memcpy(&qs[0], &a.q, 4), std::memcpy(&qs[1], &b.q, 4);
            const bool ones = qs[0] == 0x3F800000 && qs[1] == 0x3F800000;
            const float qa = ones || a.q == 0 ? 1 : 1 / a.q, qb = ones || b.q == 0 ? 1 : 1 / b.q;
            struct Side {
                float p[2], t[2], lo, hi;
                int n0, n1; // in snaps_
            };
            const auto side = [](float scale, float shift, int from, int upto, float ta, float tb, float times, float off, Side& s) {
                const int n0 = (std::min(from, upto) + 15) >> 4, n1 = (std::max(from, upto) + 15) >> 4;
                const float slope = (tb - ta) / float(upto - from);
                const auto at = [&](float n) { return (ta + slope * (n * 16 - float(from))) * times - off; };
                s.p[0] = std::floor(float(n0) * scale + shift + 0.5f), s.p[1] = std::floor(float(n1) * scale + shift + 0.5f);
                s.t[0] = at((s.p[0] - shift) / scale - 0.5f), s.t[1] = at((s.p[1] - shift) / scale - 0.5f);
                const float e0 = at(float(n0)), e1 = at(float(n1 - 1));
                s.lo = std::min(e0, e1), s.hi = std::max(e0, e1);
                return n1 > n0;
            };
            // The same by the table; false: beyond it.
            const auto snapped = [&](int k, int from, int upto, float ta, float tb, float times, float off, Side& s) {
                const int n0 = ((std::min(from, upto) + 15) >> 4) - kSnapFrom, n1 = ((std::max(from, upto) + 15) >> 4) - kSnapFrom;
                if (u32(n0) >= u32(kSnaps) || u32(n1) >= u32(kSnaps))
                    return -1;
                if (n1 <= n0)
                    return 0;
                const float slope = (tb - ta) / float(upto - from), start = float(from);
                const Snap &one = snaps_[k][size_t(n0)], &two = snaps_[k][size_t(n1)];
                s.p[0] = one.at, s.p[1] = two.at;
                s.t[0] = (ta + slope * (one.back * 16 - start)) * times - off, s.t[1] = (ta + slope * (two.back * 16 - start)) * times - off;
                if (sheet) {
                    const auto at = [&](float n) { return (ta + slope * (n * 16 - start)) * times - off; };
                    const float e0 = at(float(n0 + kSnapFrom)), e1 = at(float(n1 + kSnapFrom - 1));
                    s.lo = std::min(e0, e1), s.hi = std::max(e0, e1);
                }
                s.n0 = n0, s.n1 = n1;
                return 1;
            };
            Side h, v;
            const int across = snaps ? snapped(0, a.x, b.x, a.s * qa, b.s * qb, su, ou, h) : -1;
            const int down = across > 0 ? snapped(1, a.y, b.y, a.t * qa, b.t * qb, sv, ov, v) : across;
            if (!across || !down)
                continue;
            if (down > 0)
                least[0] = std::min(least[0], h.n0), most_n[0] = std::max(most_n[0], h.n1), least[1] = std::min(least[1], v.n0), most_n[1] = std::max(most_n[1], v.n1);
            else
                all_snap = false;
            if (down < 0 && (!side(scale_x_ * d.narrow, d.aside * scale_x_, a.x, b.x, a.s * qa, b.s * qb, su, ou, h) || !side(scale_y_, 0, a.y, b.y, a.t * qa, b.t * qb, sv, ov, v)))
                continue;
            u32 rgba;
            std::memcpy(&rgba, b.rgba, 4);
            const float z = float(std::min(b.z, zmax)) * per_z;
            // Unfiltered, a limit is its texel's middle.
            const auto edge = [&](float x, float one) {
                if (!o.linear && one > 0)
                    x = (std::floor(x / one + 1 / 256.0f) + 0.5f) * one;
                return u16(std::clamp(x, 0.0f, 1.0f) * 65535.0f + 0.5f);
            };
            u16 limit[4] = {};
            if (sheet)
                limit[0] = edge(h.lo, limit_u), limit[1] = edge(v.lo, limit_v), limit[2] = edge(h.hi, limit_u), limit[3] = edge(v.hi, limit_v);
            for (const auto [x, y] : {std::pair{0, 0}, {1, 0}, {0, 1}, {0, 1}, {1, 0}, {1, 1}}) {
                if (sheet) {
                    SheetCorner c{h.p[x], v.p[y], z, rgba, h.t[x], v.t[y], {limit[0], limit[1], limit[2], limit[3]}};
                    std::memcpy(static_cast<void*>(to++), &c, sizeof c);
                } else {
                    *to++ = {h.p[x], v.p[y], z, rgba, h.t[x], v.t[y], 1, b.fog};
                }
            }
        }
        if (all_snap && to != made) {
            bounded_ = true;
            for (int k = 0; k < 2; k++)
                bounds_[k] = snaps_[k][size_t(least[k])].at, bounds_[k + 2] = snaps_[k][size_t(most_n[k])].at;
        }
    }
    write(d, r, first, u32(to - made));
    bounded_ = false;
}

// The strips of the stages and the fighters: from the packet to the chip's corners in one go.
bool Recorder::strip(const gs::DrawState& d, const Strip& s) {
    if (s.n > kStrip)
        return false;
    if (!to_ || !d.fb || d.ztst == 0)
        return true;
    Frame& f = *to_;
    f.stats.prims += u32(s.last.size()), f.stats.strips += u32(s.last.size());
    int low = 255, high = 0;
    u32 seen = 0; // the places before this one are looked at
    for (const u32 last : s.last) {
        for (u32 k = std::max(seen, last - 2); k <= last; k++) {
            const int alpha = s.places[48 * k + 28];
            low = std::min(low, alpha), high = std::max(high, alpha);
        }
        seen = last + 1;
    }
    Ready r;
    if (!ready(d, low, high, r))
        return true;
    const u32 first = f.used, count = 3 * u32(s.last.size());
    if (first + count > f.room) {
        f.stats.lost += u32(s.last.size());
        return true;
    }
    const auto& m = r.map;
    const float per_z = (d.zmax == 0xFFFF ? 1 / 65536.0f : d.zmax == 0xFFFFFF ? 1 / 16777216.0f : 1 / 4294967296.0f) / 16;
    const u32 deepest = std::min(d.zmax, 0xFFFFFFu) << 4; // the packet has it four bits up
    const float px = scale_x_ / 16 * d.narrow, ax = d.aside * scale_x_ + mid_x_, py = scale_y_ / 16;
    alignas(16) Corner made[kStrip];
    for (u32 k = s.last[0] - 2; k <= s.last.back(); k++) {
        const u8* const from = s.places + 48 * k;
#ifdef __ARM_NEON
        const uint32x4_t at = vminq_u32(vandq_u32(vld1q_u32(reinterpret_cast<const u32*>(from + 32)), (uint32x4_t){0xFFFF, 0xFFFF, 0x0FFFFFF0, 0}), (uint32x4_t){0xFFFF, 0xFFFF, deepest, 0});
        const float32x4_t moved = vcvtq_f32_s32(vsubq_s32(vreinterpretq_s32_u32(at), (int32x4_t){s.ox, s.oy, 0, 0}));
        const float32x4_t place = vmlaq_f32((float32x4_t){ax, mid_y_, 0, 0}, moved, (float32x4_t){px, py, per_z, 0});
        const uint8x8_t rgba = vmovn_u16(vcombine_u16(vmovn_u32(vld1q_u32(reinterpret_cast<const u32*>(from + 16))), vdup_n_u16(0)));
        const float32x4_t stq = vld1q_f32(reinterpret_cast<const float*>(from));
        const float32x4_t map = vmlsq_lane_f32(vmulq_f32(stq, (float32x4_t){m.su, m.sv, 1, 0}), (float32x4_t){m.ou, m.ov, 0, 0}, vget_high_f32(stq), 0);
        float* const to = &made[k].x;
        vst1q_f32(to, place), vst1q_f32(to + 4, map);
        vst1_lane_u32(&made[k].rgba, vreinterpret_u32_u8(rgba), 0);
        made[k].fog = from[44] >> 4 | (from[45] & 15) << 4;
#else
        const auto word = [&](size_t n) {
            u32 v;
            std::memcpy(&v, from + n, 4);
            return v;
        };
        const auto real = [&](size_t n) {
            float v;
            std::memcpy(&v, from + n, 4);
            return v;
        };
        const float q = real(8);
        made[k] = {float(s32(word(32) & 0xFFFF) - s.ox) * px + ax, float(s32(word(36) & 0xFFFF) - s.oy) * py + mid_y_, float(std::min(word(40) & 0x0FFFFFF0, deepest)) * per_z,
                   u32(from[16]) | u32(from[20]) << 8 | u32(from[24]) << 16 | u32(from[28]) << 24, real(0) * m.su - q * m.ou, real(4) * m.sv - q * m.ov, q, word(44) >> 4 & 0xFF};
#endif
    }
    Corner* to = corners_for(count);
    for (const u32 last : s.last)
        for (u32 k = last - 2; k <= last; k++, to++) {
#ifdef __ARM_NEON
            const float32x4x2_t c = vld2q_f32(&made[k].x);
            vst2q_f32(&to->x, c);
#else
            *to = made[k];
#endif
        }
    write(d, r, first, count);
    return true;
}

bool Recorder::takes(const std::shared_ptr<const gs::Mesh>& m) {
    if (!meshes.corners || !to_)
        return false;
    if (!m)
        return look.models != 3;
    const bool wide = m->bones || m->pairs; // two places for a corner
    if (look.models & (wide ? 1 : 2))
        return false;
    if (m->id == last_put_)
        return true;
    if (m->moving && !wide) {
        const auto there = std::find_if(moving_.begin(), moving_.end(), [&](const auto& e) { return e.first == m->id; });
        if (there != moving_.end())
            last_ = there->second;
        else if (!put_moving(*m))
            return false;
        last_put_ = m->id;
        return true;
    }
    const Put* const at = put_.find(m->id);
    const bool known = at != nullptr, next = known && meshes.parts > 1 && at->part == (meshes.part + 1) % meshes.parts;
    if (!known || (next && (full_ || moved_ < kMoved))) {
        if (put(*m)) {
            moved_ += next ? u32(m->corners.size()) : 0;
        } else if (!known || full_) {
            return false;
        } else {
            last_ = *at;
        }
    } else {
        last_ = *at;
    }
    last_put_ = m->id;
    part_last_[last_.part] = number_;
    return true;
}

// Copies a mesh into the part being filled, or into the next when that is full.
void Recorder::with_normals(const gs::Mesh& m, gs::MeshCorner* to) {
    // The normals of what is lit or mirrors, in the corners' spare words: on an octahedron, by two numbers of 16 bits.
    for (u32 k = 0; k < m.corners.size() && k < m.normals.size(); k++) {
        const auto& v = m.normals[k];
        const float all = std::max(std::abs(v[0]) + std::abs(v[1]) + std::abs(v[2]), 1e-9f);
        float x = v[0] / all, y = v[1] / all;
        if (v[2] < 0) {
            const float a = (1 - std::abs(y)) * (x < 0 ? -1.0f : 1.0f), b = (1 - std::abs(x)) * (y < 0 ? -1.0f : 1.0f);
            x = a, y = b;
        }
        const s16 two[2] = {s16(std::lround(x * 32767)), s16(std::lround(y * 32767))};
        std::memcpy(&to[k].spare, two, 4);
    }
}

// A mesh of this picture only.
bool Recorder::put_moving(const gs::Mesh& m) {
    const u32 n = u32(m.corners.size());
    if (!meshes.moving || moving_used_ + n > Meshes::kMoving)
        return false;
    const u32 in = u32(number_) % Meshes::kPictures * Meshes::kMoving + moving_used_;
    gs::MeshCorner* const to = meshes.corners + meshes.moving * Meshes::kPart + in;
    std::memcpy(to, m.corners.data(), n * sizeof *to);
    with_normals(m, to);
    std::vector<u16>& order = meshes.order[meshes.moving];
    moving_.push_back({m.id, last_ = {meshes.moving, in, u32(order.size()), 0, ~0u}});
    for (const u16 k : m.order)
        order.push_back(u16(k + in));
    moving_used_ += n;
    return true;
}

bool Recorder::put(const gs::Mesh& mesh) {
    const gs::Mesh* const m = &mesh;
    const bool wide = m->bones || m->pairs;
    const u32 n = u32(m->corners.size());
    u32 in = (meshes.used + 1) & ~1u; // pairs, some of them
    if (n > meshes.most)
        return false;
    if (in + n > meshes.most) { // all of one within its 65,536
        const u32 next = (meshes.part + 1) % meshes.parts;
        full_ = number_ - part_last_[next] < 4;
        if (full_)
            return false;
        put_.erase_if([&](const Put& p) { return p.part == next; });
        meshes.part = next, meshes.used = in = 0, meshes.begun++;
        meshes.order[next].clear(), firsts_[next].clear();
    }
    const u32 at = meshes.part * Meshes::kPart + in;
    std::vector<u16>& order = meshes.order[meshes.part];
    std::memcpy(meshes.corners + at, m->corners.data(), n * sizeof(gs::MeshCorner));
    if (!wide)
        with_normals(*m, meshes.corners + at);
    u32 bones = 0;
    for (u32 k = 0; m->pairs && k + 1 < n; k += 2) {
        gs::MeshPair c;
        std::memcpy(static_cast<void*>(&c), &m->corners[k], sizeof c);
        bones = std::max({bones, c.bone[0] + 1u, c.bone[1] + 1u});
    }
    put_[m->id] = last_ = {meshes.part, in, u32(order.size()), bones, u32(firsts_[meshes.part].size())};
    for (const gs::MeshPart& p : m->parts)
        firsts_[meshes.part].push_back(first_of(*m, p));
    for (const u16 k : m->order)
        order.push_back(u16(k + in / (wide ? 2 : 1)));
    if (const size_t from = last_.order; meshes.fixed && from < Meshes::kFixed)
        std::memcpy(meshes.fixed + meshes.part * Meshes::kFixed + from, order.data() + from, (std::min<size_t>(order.size(), Meshes::kFixed) - from) * 2);
    meshes.used = in + n;
    return true;
}

// What the programs can do: the game's stages have nearly nothing else.
bool Recorder::shades(const gs::MeshShade& s) {
    if (s.thrown)
        return true;
    const bool looks = s.mirror || s.look == 0 || s.look == 1 || s.look == 2 || s.look == 3 || s.look == 7;
    return looks && (s.mirror || s.light == 0 || s.light == 2);
}

const std::vector<Recorder::Box>& Recorder::boxes(const gs::Mesh& m, const gs::MeshPart* part) {
    const std::pair<u64, u32> key{m.id, part ? part->first : ~0u};
    if (const auto at = boxes_.find(key); at != boxes_.end())
        return at->second;
    if (!m.moving && boxes_.size() >= 256) // of the stages and fighters before
        boxes_.clear();
    std::vector<Box>& to = m.moving ? once_[part != nullptr] : boxes_[key]; // a mesh of one picture is not kept: it would push the stage's out
    to.clear();
    struct Ends {
        float low[3] = {1e9f, 1e9f, 1e9f}, high[3] = {-1e9f, -1e9f, -1e9f};
        void add(float x, float y, float z) {
            const float at[3] = {x, y, z};
            for (int i = 0; i < 3; i++)
                low[i] = std::min(low[i], at[i]), high[i] = std::max(high[i], at[i]);
        }
        Box box(u32 bone) const {
            Box b{.bone = bone};
            for (int i = 0; i < 3; i++)
                b.mid[i] = (low[i] + high[i]) / 2, b.half[i] = (high[i] - low[i]) * 0.5001f;
            return b;
        }
    };
    if (part) {
        for (u32 k = 0; k < part->count; k += 24) {
            Ends e;
            for (u32 c = k; c < std::min(k + 24, part->count); c++) {
                const gs::MeshCorner& at = m.corners[m.order[part->first + c]];
                e.add(at.x, at.y, at.z);
            }
            to.push_back(e.box(0));
        }
        return to;
    }
    // A corner is its two bones' places for it, each by its share of one: between the two, and so within the boxes' own edges.
    Ends ends[gs::MeshJoints::kBones];
    for (size_t k = 0; k + 1 < m.corners.size(); k += 2) {
        gs::MeshPair at;
        std::memcpy(static_cast<void*>(&at), &m.corners[k], sizeof at);
        if (at.bone[0] >= gs::MeshJoints::kBones || at.bone[1] >= gs::MeshJoints::kBones || at.a[3] < 0 || at.b[3] < 0 || std::abs(at.a[3] + at.b[3] - 1) > 0.001f)
            return to.clear(), to; // none: not known
        for (const auto& [v, bone] : {std::pair{at.a, at.bone[0]}, std::pair{at.b, at.bone[1]}}) {
            if (v[3] > 1e-4f)
                ends[bone].add(v[0] / v[3], v[1] / v[3], v[2] / v[3]);
            else if (std::abs(v[0]) + std::abs(v[1]) + std::abs(v[2]) > 1e-3f)
                return to.clear(), to;
        }
    }
    for (u32 b = 0; b < gs::MeshJoints::kBones; b++)
        if (ends[b].low[0] <= ends[b].high[0])
            to.push_back(ends[b].box(b));
    return to;
}

// A silhouette goes into a target: where on it, by the boxes of its bones, as the program puts them.
void Recorder::cast(u16 target, const gs::Mesh& m, const Joint& bones, const Place& p, u32 whose) {
    if (target >= casts_.size() || !casts_[target].known || casts_[target].last == whose)
        return;
    Cast& c = casts_[target];
    c.last = whose;
    const std::vector<Box>& all = boxes(m, nullptr);
    const float w = p.row[3][3];
    c.known = !all.empty() && p.row[0][3] == 0 && p.row[1][3] == 0 && w > 0;
    for (const Box& b : all) {
        if (!c.known || b.bone >= bones.bones) {
            c.known = false;
            return;
        }
        const auto& j = &bones.row[b.bone * gs::MeshJoints::kRows];
        float mid[2], half[2];
        for (int i = 0; i < 2; i++) {
            const auto by = [&](int k) { return p.row[0][i] * j[k][0] + p.row[1][i] * j[k][1]; };
            const float x = by(0), y = by(1), z = by(2);
            mid[i] = ((x * b.mid[0] + y * b.mid[1] + z * b.mid[2] + by(3) + p.row[3][i]) / w + 1) * 0.5f;
            half[i] = (std::abs(x) * b.half[0] + std::abs(y) * b.half[1] + std::abs(z) * b.half[2]) / w * 0.5f;
        }
        c.known = std::abs(mid[0]) + half[0] < 1e6f && std::abs(mid[1]) + half[1] < 1e6f;
        c.x0 = std::min(c.x0, mid[0] - half[0]), c.x1 = std::max(c.x1, mid[0] + half[0]);
        c.y0 = std::min(c.y0, mid[1] - half[1]), c.y1 = std::max(c.y1, mid[1] + half[1]);
    }
}

// Where on the target a thrown shadow can be: the part of each triangle that the silhouettes lie over, seen. Where they come to the edge of
// their picture they go on outside it, as the texture's last points do. Every triangle is still drawn, within these limits. False: not known.
bool Recorder::reach(const Cast& from, const gs::Mesh& m, const gs::MeshPart& part, const float (&view)[4][4], const float (&map)[4], const float (&row)[4][4], const TargetSize& on, s16 (&clip)[4]) {
    struct Point {
        float s, t, x, y, w;
    };
    constexpr float kAround = 0.01f, kFar = 1e9f; // some points of the picture more, for the filter
    const bool some = from.known && from.x1 >= from.x0;
    if (from.known && !some)
        return false;
    const float s0 = some && from.x0 > 2 * kAround ? from.x0 - kAround : -kFar, s1 = some && from.x1 < 1 - 2 * kAround ? from.x1 + kAround : kFar;
    const float t0 = some && from.y0 > 2 * kAround ? from.y0 - kAround : -kFar, t1 = some && from.y1 < 1 - 2 * kAround ? from.y1 + kAround : kFar;
    if (s0 == -kFar && s1 == kFar && t0 == -kFar && t1 == kFar)
        return false;
    const float us[4] = {view[0][0] * map[0], view[1][0] * map[0], view[2][0] * map[0], view[3][0] * map[0] + map[2]};
    const float ut[4] = {view[0][1] * map[1], view[1][1] * map[1], view[2][1] * map[1], view[3][1] * map[1] + map[3]};
    const std::vector<Box>& near = boxes(m, &part);
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
    for (u32 k = 0; k + 2 < part.count; k += 3) {
        // Most of the ground is far from it: eight triangles at once are asked first, then the three corners, as the rest takes the console long.
        if (k % 24 == 0) {
            const Box& b = near[k / 24];
            const auto off = [&](const float (&u)[4], float low, float high) {
                const float mid = u[0] * b.mid[0] + u[1] * b.mid[1] + u[2] * b.mid[2] + u[3], half = std::abs(u[0]) * b.half[0] + std::abs(u[1]) * b.half[1] + std::abs(u[2]) * b.half[2];
                return mid + half < low || mid - half > high;
            };
            if (off(us, s0, s1) || off(ut, t0, t1)) {
                k += 21;
                continue;
            }
        }
        const u16* const order = &m.order[part.first + k];
        float s[3], t[3];
        for (u32 c = 0; c < 3; c++) {
            const gs::MeshCorner& at = m.corners[order[c]];
            s[c] = us[0] * at.x + us[1] * at.y + us[2] * at.z + us[3], t[c] = ut[0] * at.x + ut[1] * at.y + ut[2] * at.z + ut[3];
        }
        if ((s[0] < s0 && s[1] < s0 && s[2] < s0) || (s[0] > s1 && s[1] > s1 && s[2] > s1) || (t[0] < t0 && t[1] < t0 && t[2] < t0) || (t[0] > t1 && t[1] > t1 && t[2] > t1))
            continue;
        Point shape[8], cut[8];
        size_t n = 3;
        for (u32 c = 0; c < 3; c++) {
            const gs::MeshCorner& at = m.corners[order[c]];
            const auto by = [&](int i) { return row[0][i] * at.x + row[1][i] * at.y + row[2][i] * at.z + row[3][i]; };
            shape[c] = {s[c], t[c], by(0), by(1), by(3)};
        }
        // The four sides of what lies there, and what is before the eye.
        for (int side = 0; side < 5 && n; side++) {
            const auto in = [&](const Point& p) { return side == 0 ? p.s - s0 : side == 1 ? s1 - p.s : side == 2 ? p.t - t0 : side == 3 ? t1 - p.t : p.w - 1e-3f; };
            size_t to = 0;
            for (size_t i = 0; i < n; i++) {
                const Point &a = shape[i], &b = shape[(i + 1) % n];
                const float ia = in(a), ib = in(b);
                if (ia >= 0)
                    cut[to++] = a;
                if ((ia >= 0) != (ib >= 0)) {
                    const float f = ia / (ia - ib);
                    cut[to++] = {a.s + (b.s - a.s) * f, a.t + (b.t - a.t) * f, a.x + (b.x - a.x) * f, a.y + (b.y - a.y) * f, a.w + (b.w - a.w) * f};
                }
            }
            std::copy(cut, cut + to, shape), n = to;
        }
        for (size_t i = 0; i < n; i++) {
            const float x = (shape[i].x / shape[i].w + 1) * 0.5f * float(on.w), y = (shape[i].y / shape[i].w + 1) * 0.5f * float(on.h);
            if (!(std::abs(x) < 1e8f && std::abs(y) < 1e8f))
                return false;
            x0 = std::min(x0, x), y0 = std::min(y0, y), x1 = std::max(x1, x), y1 = std::max(y1, y);
        }
    }
    const auto within = [](float a, int low, int high) { return int(std::clamp(a, float(low), float(high))); };
    const int left = within(x0 - 2, clip[0], clip[0] + clip[2]), top = within(y0 - 2, clip[1], clip[1] + clip[3]);
    const int right = within(x1 + 3, left, clip[0] + clip[2]), bottom = within(y1 + 3, top, clip[1] + clip[3]);
    if (right <= left || bottom <= top) // nowhere: one pixel, as no size at all may not mean that to every driver
        clip[2] = std::min<s16>(clip[2], 1), clip[3] = std::min<s16>(clip[3], 1);
    else
        clip[0] = s16(left), clip[1] = s16(top), clip[2] = s16(right - left), clip[3] = s16(bottom - top);
    return true;
}

u32 Recorder::layer_on(u64 key) {
    if (surfaces_used_ * 2 >= surfaces_.size()) {
        std::vector<Surface> old(surfaces_.size() * 2);
        old.swap(surfaces_);
        for (const Surface& s : old)
            if (s.number == number_) {
                size_t at = s.key & (surfaces_.size() - 1);
                while (surfaces_[at].number == number_)
                    at = (at + 1) & (surfaces_.size() - 1);
                surfaces_[at] = s;
            }
    }
    for (size_t at = key & (surfaces_.size() - 1);; at = (at + 1) & (surfaces_.size() - 1)) {
        Surface& s = surfaces_[at];
        if (s.number != number_)
            return s = {key, number_, 1}, surfaces_used_++, 0;
        if (s.key == key)
            return s.times++;
    }
}

// How many of the GS's own steps of depth nearer a part goes, and what is counted for those after it.
u64 Recorder::first_of(const gs::Mesh& m, const gs::MeshPart& part) {
    if (!part.count)
        return 0;
    u32 words[3];
    std::memcpy(words, &m.corners[m.order[part.first]].x, sizeof words);
    u64 key = 0;
    for (const u32 w : words)
        key = (key ^ w) * 0x9E3779B97F4A7C15ull, key ^= key >> 29;
    return key;
}
float Recorder::step_of(const gs::DrawState& d, bool leaves_depth, const gs::Mesh& m, const gs::MeshPart& part, const gs::MeshPlace& place) {
    // The chip's own rounding is not the same for every program (a sixteenth of a step): one layer over another that has left its depth goes a
    // little nearer still. Without it they come and go on the console.
    if (const u32 whose = m.pairs && place.joints ? place.id : 0; over_id_ != whose || std::memcmp(over_, place.clip, sizeof over_) != 0) {
        std::memcpy(over_, place.clip, sizeof over_), over_id_ = whose, layers_ = 0;
        u32 words[16];
        std::memcpy(words, place.clip, sizeof words);
        over_key_ = whose;
        for (const u32 w : words)
            over_key_ = (over_key_ ^ w) * 0x9E3779B97F4A7C15ull, over_key_ ^= over_key_ >> 29;
    }
    // Three are not enough for a model of twenty (stage 9's floor): what comes again on the very same surface goes higher by itself.
    u32 again = 0;
    // What must be nearer than what is there (ztst 3: thrown shadows) is not to darken a place twice: always the same step, and not counted.
    const bool once = d.ztst == 3;
    const bool over = d.abe || d.layer; // what is solid of a blended model lies as near as the rest of it (docs/dev/PAINTER_CONTRACT.md of the core)
    if (over && !once && leaves_depth && part.count) {
        const u64 first = last_put_ == m.id && last_.firsts != ~0u ? firsts_[last_.part][last_.firsts + size_t(&part - m.parts.data())] : first_of(m, part);
        u64 key = ((over_key_ + part.count) ^ first) * 0x9E3779B97F4A7C15ull;
        key ^= key >> 29;
        again = layer_on(key);
    }
    const u32 before = layers_;
    layers_ += over && !once && leaves_depth;
    if (!over || once)
        return over ? 1.0f : -1.0f;
    float step = 1.0f + 0.25f * float(std::min(before, 3u) + std::min(again, 3u));
    // Other models on the very same place are no layers of this one: a panel in Tekken Force has its number, a shine and the lit digits in three. A small one
    // whose first corner comes out where that of one of the last small ones did goes over it.
    if (look.stacks && !m.pairs && !place.skin && part.count && part.count <= 24) {
        const gs::MeshCorner& c = m.corners[m.order[part.first]];
        float at[4];
        for (int k = 0; k < 4; k++)
            at[k] = place.clip[0][k] * c.x + place.clip[1][k] * c.y + place.clip[2][k] * c.z + place.clip[3][k];
        if (at[3] > 0) {
            const float q = 1 / at[3];
            const Stacked now = {at[0] * q, at[1] * q, at[2] * q, step, number_};
            for (const Stacked& was : stacked_)
                if (was.number == number_ && std::abs(was.x - now.x) < 0.05f && std::abs(was.y - now.y) < 0.05f && std::abs(was.z - now.z) < 0.5f)
                    step = std::max(step, std::min(was.step + 0.25f, 2.5f));
            if (leaves_depth)
                stacked_[stacked_next_++ % 8] = {now.x, now.y, now.z, step, number_};
        }
    }
    return step;
}

// The least and the greatest alpha of its corners.
void Recorder::alphas_of(const gs::Mesh& m, const gs::MeshPart& part, const gs::MeshPlace& place, int& low, int& high) {
    const auto alpha = [&](u8 a) { return int(std::clamp(float(a) * place.alpha, 0.0f, 255.0f)); };
    const gs::MeshJoints* const joints = m.pairs ? place.joints : nullptr;
    const int a0 = joints ? int(std::clamp(joints->ambient[3] * 128, 0.0f, 255.0f)) : alpha(part.low), a1 = joints ? a0 : alpha(part.high);
    const gs::MeshShade* const shade = part.shade >= 0 && place.lit ? &m.shades[size_t(part.shade)] : nullptr;
    const int one = m.pairs == 2 ? 128 : shade && shade->thrown ? (shade->thrown == 1 ? 128 : 0) : -1; // the same for all of it
    low = one >= 0 ? one : std::min(a0, a1), high = one >= 0 ? one : std::max(a0, a1);
}

// Beside the picture, so not drawn; but what comes after it on the same model lies as many steps nearer as if it had been.
void Recorder::left_out(const gs::DrawState& d, const gs::Mesh& m, const gs::MeshPart& part, const gs::MeshPlace& place) {
    if (!to_ || !d.fb || d.ztst == 0)
        return;
    int low = 0, high = 0;
    alphas_of(m, part, place, low, high);
    if (const Ready* const r = noted(d, low, high))
        step_of(d, r->draw.depth_write, m, part, place);
}

void Recorder::mesh(const gs::DrawState& d, const gs::Mesh& m, const gs::MeshPart& part, const gs::MeshPlace& place) {
    if (!to_ || !d.fb || d.ztst == 0)
        return;
    Frame& f = *to_;
    f.stats.prims += part.count / 3, f.stats.meshes += part.count / 3;
    const gs::MeshJoints* const joints = m.pairs ? place.joints : nullptr;
    const gs::MeshShade* const shade = part.shade >= 0 && place.lit ? &m.shades[size_t(part.shade)] : nullptr;
    int low = 0, high = 0;
    alphas_of(m, part, place, low, high);
    const Ready* const known = noted(d, low, high);
    if (!known)
        return;
    Ready r = *known;
    Draw& o = r.draw;
    const Put& put = last_; // takes() has just been asked
    const TargetSize& on = targets_[o.target];
    // The GS's pixels to the target's space, from -1 to 1: x times one and w times another. The game draws
    // a place again for a layer over it, at the same depth: strips have it in whole steps, so what is under is put a step farther here
    // and what goes over it a step nearer.
    const float sx = scale_x_ * d.narrow * 2 / float(on.w), tx = (d.aside * scale_x_ + mid_x_) * 2 / float(on.w) - 1, sy = scale_y_ * 2 / float(on.h), ty = mid_y_ * 2 / float(on.h) - 1;
    const float step = step_of(d, o.depth_write, m, part, place);
    const float deep = d.zmax == 0xFFFF ? 65536.0f : d.zmax == 0xFFFFFF ? 16777216.0f : 4294967296.0f;
    Place p;
    for (int k = 0; k < 4; k++) {
        const float* const c = place.clip[k];
        p.row[k][0] = c[0] * sx + c[3] * tx, p.row[k][1] = c[1] * sy + c[3] * ty, p.row[k][2] = (c[2] + step * c[3]) / deep, p.row[k][3] = c[3];
    }
    p.lit[0] = place.fog / 255, p.lit[1] = place.fog_by_w / 255, p.lit[2] = place.alpha, p.lit[3] = 1 / deep;
    if (f.places.empty() || std::memcmp(&f.places.back(), &p, sizeof p) != 0)
        f.places.push_back(p);
    // The sky is at no depth at all, and all of it at the same: where nothing is yet, half a step before that. It leaves no depth, as it would be none.
    if (part.backdrop)
        o.depth_write = false;
    o.mesh = true, o.backdrop = part.backdrop, o.away = part.both_sides ? 0 : place.turned ? 1 : 2;
    o.place = u16(f.places.size() - 1), o.part = u16(put.part);
    if (place.skin) {
        if (f.skins.empty() || skin_mesh_ != m.id || &part == m.parts.data()) { // the parts of a batch come one after the other
            const gs::MeshSkin& s = *place.skin;
            Skin& to = f.skins.emplace_back();
            to.bones = m.bones, skin_mesh_ = m.id;
            for (u32 b = 0; b < m.bones; b++)
                for (int row = 0; row < 3; row++)
                    for (int k = 0; k < 4; k++)
                        to.bone[3 * b + u32(row)][k] = s.bone[b][k][row];
            std::memcpy(to.light, s.lights, sizeof to.light);
            for (int k = 0; k < 4; k++) {
                for (int l = 0; l < 3; l++)
                    to.colour[l][k] = k < 3 ? s.colour[l][k] : 0;
                to.ambient[k] = s.ambient[k] / 255, to.towards[k] = s.towards[k];
            }
            to.ambient[3] = s.offset[0], to.towards[3] = s.offset[1];
        }
        o.skin = true, o.mirror = part.mirror, o.shine = part.shine, o.hold = u16(f.skins.size() - 1);
        o.power[0] = float(1u << std::min<u32>(part.shine_doubled, 20)), o.power[1] = part.shine_by;
    }
    if (joints) {
        if (joint_id_ != place.id || f.joints.empty()) {
            joint_id_ = place.id;
            Joint& to = f.joints.emplace_back();
            to.bones = std::min(put.bones, gs::MeshJoints::kBones);
            std::memcpy(to.row, joints->row, size_t(to.bones) * gs::MeshJoints::kRows * 16);
            for (int k = 0; k < 4; k++) {
                for (int l = 0; l < 3; l++)
                    to.hue[l][k] = k < 3 ? joints->colour[l][k] * (128 / 255.0f) : 0;
                to.ambient[k] = joints->ambient[k] / 255;
            }
            to.ambient[3] = std::clamp(joints->ambient[3] * 128, 0.0f, 255.0f) / 255;
        }
        o.joint = true, o.hold = u16(f.joints.size() - 1), o.flat = m.pairs == 2;
    }
    if (shade) {
        if (lamps_id_ != place.id || f.lamps.empty()) {
            lamps_id_ = place.id;
            Lamps& to = f.lamps.emplace_back();
            const gs::ModelAt& at = *place.lit;
            std::memcpy(to.world, at.world, sizeof to.world), std::memcpy(to.view, at.view, sizeof to.view), std::memcpy(to.lamps, at.lamps, sizeof to.lamps), std::memcpy(to.lights, at.lights, sizeof to.lights);
            for (float& k : to.lights[3]) // what there is without the lamps
                k /= 255;
        }
        o.hold = u16(f.lamps.size() - 1), o.thrown = shade->thrown;
        if (o.thrown && !look.throws)
            return;
        if (!shade->thrown) {
            o.env = shade->mirror || shade->look == 1 ? 1 : shade->look == 2 || shade->look == 3 ? 2 : shade->look == 7 ? 3 : 0;
            o.lamp = !shade->mirror && shade->light == 2;
        }
    }
    const auto& t = r.map;
    o.map[0] = t.su, o.map[1] = t.sv, o.map[2] = (part.scrolls ? place.scroll[0] * t.su : 0) - t.ou, o.map[3] = (part.scrolls ? place.scroll[1] * t.sv : 0) - t.ov;
    if (o.flat && look.tight)
        cast(o.target, m, f.joints.back(), p, place.id);
    if (look.tight && o.thrown && !o.wrap && o.blend && o.source < casts_.size())
        reach(casts_[o.source], m, part, place.lit->view, o.map, p.row, on, o.clip);
    const auto shown = [&](u32 every) { // how many pixels, by one in so many of its triangles
        const u32 size = m.bones ? 2 : 1;
        float area = 0;
        for (u32 k = 0; k + 2 < part.count; k += 3 * every) {
            float at_screen[3][3]; // of the GL's own numbers: x, y and w
            for (u32 c = 0; c < 3; c++) {
                const gs::MeshCorner& at = m.corners[size_t(m.order[part.first + k + c]) * size];
                const auto by = [&](int i) { return p.row[0][i] * at.x + p.row[1][i] * at.y + p.row[2][i] * at.z + p.row[3][i]; };
                at_screen[c][0] = by(0), at_screen[c][1] = by(1), at_screen[c][2] = by(3);
            }
            area += shows(o, at_screen) * float(on.w) * float(on.h);
        }
        return area * float(every);
    };
    // The arena has a lamp's few pixels between the beams of one lamp and the next, which are some four pictures together.
    if (look.gathers && look.small_mists && o.depth_write && o.blend && !o.subtract && part.count <= 12 && !place.skin && !joints && !shade && o.dst == Draw::kLessSrcAlpha && !f.draws.empty() &&
        f.draws.back().target == o.target && may_be_small(f.draws.back()))
        o.little = shown(1) < 0.01f * float(on.w) * float(on.h);
    bool measure = false;
    Area* const about = look.small_mists && !m.moving && soft(o) && !(o.depth_write && r.passes && !r.fails) ? &area_of(u64(m.id) << 24 ^ part.first, measure) : nullptr;
    if (measure)
        about->area = shown(std::max(1u, part.count / 3 / 16));
    o.area = about ? about->area : 0;
    write(d, r, put.order + part.first, part.count);
}

// The corners from `first` on are drawn; of a mesh, those its order has there.
void Recorder::write(const gs::DrawState& d, const Ready& r, u32 first, u32 count) {
    if (!count)
        return;
    Frame& f = *to_;
    const Draw& o = r.draw;
    const u32 kept = first;
    if (!o.mesh)
        f.used += count;
    Corner* const corners = made_.data(); // no mesh's
    const u8 mask = r.mask;
    const bool passes = r.passes, fails = r.fails;
    // What the processor cuts and places over ground that the chip places: the sheen on a stage's floor, two triangles larger than the picture. The two
    // depths come out a step apart at times, and one of the triangles was gone for a picture: a dark wedge on the floor. It goes a little nearer.
    bed_.clear();
    if (look.leads && !o.mesh && o.blend && o.depth == 2 && o.kind != Draw::kSheet && o.src == Draw::kDstAlpha) {
        const float one = 1 / (d.zmax == 0xFFFF ? 65536.0f : d.zmax == 0xFFFFFF ? 16777216.0f : 4294967296.0f);
        // Its depth isn't to come nearer with it: what lies on it next, a quarter of a step over it, would be gone (the light on the Mall's stairs).
        // So it leaves none, and one farther than its own comes after it.
        if (look.beds && o.depth_write && passes && f.used + count <= f.room) {
            bed_.resize(count);
            for (u32 k = 0; k < count; k++)
                bed_[k] = corners[k], bed_[k].z = std::max(bed_[k].z - 1.5f * one, 0.0f);
        }
        for (u32 k = 0; k < count; k++)
            corners[k].z = std::min(corners[k].z + 4 * one, 1.0f);
    }

    // One paint is up to two draws over the same corners; a run of paints alike keeps them together.
    Draw now[2];
    size_t n = 0;
    const auto add = [&](u8 write, bool z, u8 test) {
        Draw& w = now[n++] = o;
        w.again = o.copy && (n > 1 || (copied_ == d.tex && copied_to_ == o.target));
        w.first = first, w.count = count, w.test = test, w.ref = test == 1 ? 0 : float(d.aref) / 128;
        w.mask = u8(mask & write & (w.fixed_alpha || w.lift ? 7 : 15)), w.depth_write = z && w.depth_write;
        if (!w.mask && !w.depth_write)
            n--;
    };
    const bool beds = !bed_.empty();
    static constexpr u8 kNot[8] = {1, 0, 5, 6, 7, 2, 3, 4}; // what fails a test passes this one
    const bool both = passes && fails;
    if (passes)
        add(15, true, both ? u8(d.atst) : 1);
    if (fails && d.afail != 0)
        add(d.afail == 1 ? 15 : d.afail == 2 ? 0 : 7, d.afail == 2, both ? kNot[d.atst] : 1);
    for (size_t k = 0; beds && k < n; k++)
        if (now[k].depth_write)
            now[k].depth_write = false;
        else if (k == 0)
            bed_.clear(); // it leaves none
    // What multiplies what is under it lies on something that has left the same depth already: its own is not needed, and the two draws are one.
    if (look.lifts && n == 2 && o.lift && o.mesh && now[0].mask == now[1].mask)
        now[0].depth_write = now[1].depth_write = false;
    // What passes and what fails is put out alike, as when neither leaves its depth: one draw without a test, which the chip has a much
    // easier time with, and in the game's order.
    if (n == 2 && now[0].mask == now[1].mask && now[0].depth_write == now[1].depth_write)
        n = 1, now[0].test = 1, now[0].ref = 0;
    // A shape cut out of its texture, blended over what is there: what is solid, then its soft edge. In one draw the edge leaves its depth too,
    // and only what is wholly clear is left out. The two of them are most of the chip's work in the Jungle (docs/HANDOFF.md, 2026-12-26).
    // Not for soft layers, as the beach's wet sand: what comes after them would be missing.
    if (look.cuts && n == 2 && o.texture != kNoSlot && kept_[o.texture].cut && now[0].test == 4 && now[0].ref == 1 && o.blend && !o.subtract && o.dst == Draw::kLessSrcAlpha && now[0].mask == now[1].mask &&
        now[0].depth_write)
        n = 1, now[0].test = 6, now[0].ref = 0;
    // What fails is as good as clear and is blended by its own alpha: it changes nothing. A fighter's shadow is so on all of the ground
    // it could fall on.
    if (!look.unseen && n == 2 && now[1].test == 3 && now[1].ref == 0 && o.blend && !o.subtract && !now[1].depth_write && !o.fixed_alpha && !o.lift && o.dst == Draw::kLessSrcAlpha &&
        (o.src == Draw::kZero || o.src == Draw::kSrcAlpha || (o.src == Draw::kOne && o.times[0] == 0)))
        n = 1;
    for (size_t k = 0; k < n; k++)
        now[k].floats = !look.halves;
    // A spark's strength is the blend's own number, another for each: of a hit's burst every one was a draw by itself, over a hundred of them for next to no
    // pixels. In its corners' colours they are one. Only where the colour, times the texture's, stays within one: it is cut there before the strength counts.
    if (look.bakes && n == 1 && !o.mesh && now[0].blend && !now[0].subtract && !now[0].lift && !now[0].fixed_alpha && !now[0].fog && now[0].test == 1 && now[0].src == Draw::kOne && now[0].dst == Draw::kOne &&
        now[0].times[1] == 0 && now[0].times[0] <= 2 && (now[0].mask & 8) == 0 && (now[0].kind == Draw::kPlain || now[0].tfx == 0) && count <= 600) {
        // Over one (a phone booth's glass, seven of them round 1.7) all are two, with darker corners. The cut makes no difference there: what is over one
        // before a strength over one is over one in the picture too.
        const float strength = now[0].times[0] > 1 ? 2 : 1;
        const u32 most = strength > 1 || now[0].kind == Draw::kPlain ? 255 : 128;
        bool fits = true;
        Corner* const c = corners; // a sprite's has its colour in the same place
        for (u32 k = 0; fits && k < count; k++)
            fits = (k && c[k].rgba == c[k - 1].rgba) || ((c[k].rgba & 255) <= most && (c[k].rgba >> 8 & 255) <= most && (c[k].rgba >> 16 & 255) <= most);
        if (fits) {
            const u32 by = u32(std::lround(now[0].times[0] / strength * 65536));
            u32 last = 0, made = 0; // a sprite's six are alike
            for (u32 k = 0; by != 65536 && k < count; k++) {
                const u32 was = c[k].rgba;
                if (k && was == last) {
                    c[k].rgba = made;
                    continue;
                }
                const auto one = [&](u32 at) { return ((was >> at & 255) * by + 32768) >> 16 << at; };
                last = was, made = c[k].rgba = one(0) | one(8) | one(16) | (was & 0xFF000000);
            }
            now[0].times[0] = strength, now[0].fix = 0;
        }
    }
    if (n && !o.mesh && may_be_small(now[0])) {
        // Of a long list some 128 triangles stand for all, each of another sprite (two triangles): with 16 the Jungle's drops, a thousand in one list, were
        // found up to two pictures too large or small, and what goes to the small picture is decided by 1.6.
        const u32 all = count / 3, one_in = std::max(1u, all / 128), every = one_in + (one_in > 1 ? one_in & 1 : 0);
        float area = 0;
        u32 looked = 0;
        for (u32 k = 0; k < all; k += every, looked++) {
            const Corner* const c = &corners[k * 3];
            area += covers(now[0], targets_[o.target], {c[0].x, c[1].x, c[2].x}, {c[0].y, c[1].y, c[2].y});
        }
        now[0].area = looked ? area * float(all) / float(looked) : 0;
        if (bounded_)
            box_of(now[0], bounds_[0], bounds_[1], bounds_[2], bounds_[3]);
        else
            box_of(now[0], corners, count);
        for (size_t k = 1; k < n; k++)
            std::memcpy(now[k].box, now[0].box, sizeof now[k].box);
    }
    if (n && !o.mesh && now[0].depth == 1 && now[0].depth_write && now[0].test == 1 && targets_[o.target].depth)
        now[0].levels = levels(now[0], corners, count);
    // Two draws over a run are the two of each only when one doesn't cover the other's: what is hard first, then the soft edges.
    // A mesh's draws are the last write()'s, so that they have the same places in the order.
    bool goes_on = n > 0 && f.draws.size() >= n && (!o.mesh || last_n_ >= n);
    for (size_t k = 0; goes_on && k < n; k++) {
        const Draw& was = f.draws[f.draws.size() - n + k];
        goes_on = was.same(now[k]) && (o.mesh || was.first + was.count == first);
    }
    if (o.mesh && n) {
        const bool stays = meshes.fixed && o.part < meshes.parts && kept + count <= Meshes::kFixed;
        const u32 there = o.part * Meshes::kFixed + kept; // where it stays
        const u16* const order = meshes.order[o.part].data();
        const auto room = [&](u32 more) { return f.order_used + Frame::kOrderStep + more <= f.order_room || (f.stats.lost += count / 3, false); };
        if (goes_on) {
            Draw* const was = &f.draws[f.draws.size() - n];
            if (stays && was[0].first + was[0].count == there) {
                // The one before ends where this begins.
            } else {
                if (was[0].first + was[0].count != f.order_used || was[0].first < f.order_from) { // it was drawn from where it stays: together they are a picture's own
                    if (!room(was[0].count + count))
                        return;
                    const u32 at = (f.order_used + Frame::kOrderStep - 1) & ~(Frame::kOrderStep - 1);
                    std::memcpy(f.order + at, order + (was[0].first - o.part * Meshes::kFixed), was[0].count * 2);
                    f.order_used = at + was[0].count;
                    for (size_t k = 0; k < n; k++)
                        was[k].first = at;
                } else if (!room(count)) {
                    return;
                }
                std::memcpy(f.order + f.order_used, order + kept, count * 2), f.order_used += count;
            }
        } else if (stays) {
            first = there;
        } else {
            if (!room(count))
                return;
            first = (f.order_used + Frame::kOrderStep - 1) & ~(Frame::kOrderStep - 1);
            std::memcpy(f.order + first, order + kept, count * 2);
            f.order_used = first + count;
        }
        for (size_t k = 0; k < n; k++)
            now[k].first = first;
    }
    // What else goes into a target: clear ground, all over it, or anything.
    if (n && !o.flat && (mask & 8)) {
        if (casts_.size() < targets_.size())
            casts_.resize(targets_.size());
        const TargetSize& t = targets_[o.target];
        bool clear = !o.mesh && o.kind == Draw::kPlain && !o.blend && now[0].test == 1 && !o.depth && count == 6 && o.clip[0] <= 0 && o.clip[1] <= 0 && o.clip[2] >= t.w && o.clip[3] >= t.h;
        float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
        for (u32 k = 0; clear && k < count; k++) {
            const Corner& c = corners[k];
            clear = c.rgba >> 24 == 0;
            x0 = std::min(x0, c.x), y0 = std::min(y0, c.y), x1 = std::max(x1, c.x), y1 = std::max(y1, c.y);
        }
        casts_[o.target] = {.known = clear && x0 <= 0.5f && y0 <= 0.5f && x1 >= float(t.w) - 0.5f && y1 >= float(t.h) - 0.5f};
    }
    if (o.copy && n)
        copied_ = d.tex, copied_to_ = o.target;
    if (n)
        last_n_ = n;
    for (size_t k = 0; k < n; k++)
        if (goes_on) {
            Draw& to = f.draws[f.draws.size() - n + k];
            to.count += count, to.area += now[k].area, to.little &= now[k].little;
            for (int i = 0; i < 4; i++)
                to.box[i] = i < 2 ? std::min(to.box[i], now[k].box[i]) : std::max(to.box[i], now[k].box[i]);
        } else {
            f.draws.push_back(now[k]);
        }
    if (!o.mesh)
        std::memcpy(static_cast<void*>(f.corners + first), corners, count * sizeof(Corner)); // whole and in order: this memory is written through
    if (!bed_.empty() && n) {
        Draw w;
        w.first = f.used, w.count = count, w.mask = 0, w.depth = 2, w.depth_write = true, w.target = o.target;
        std::copy(o.clip, o.clip + 4, w.clip), std::copy(o.box, o.box + 4, w.box);
        std::memcpy(static_cast<void*>(f.corners + w.first), bed_.data(), count * sizeof(Corner));
        f.used += count, f.draws.push_back(w), last_n_ = 1;
    }
}

// A shadow's silhouette is drawn between two of the picture's draws. The chip works by tiles: to leave a target and come back is to write all of
// it to memory and read it again, colours and depth. So what fills a target of its own, all of it anew and from no other target, goes before
// everything else; when that happens to one target more than once, each time but the last gets a target of its own.
void Recorder::shadows_first(Frame& f) {
    struct Run {
        size_t from, to;
        u16 was, now;
    };
    std::vector<Run> runs;
    std::vector<u16> stay;
    const auto begins = [&](const Draw& d) { // all of it anew
        const TargetSize& t = targets_[d.target];
        if (d.mesh || d.kind != Draw::kPlain || d.blend || d.test != 1 || d.mask != 15 || d.depth || d.count != 6 || d.clip[0] > 0 || d.clip[1] > 0 || d.clip[0] + d.clip[2] < t.w || d.clip[1] + d.clip[3] < t.h)
            return false;
        float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
        for (u32 k = 0; k < 6; k++) {
            const Corner& c = f.corners[d.first + k];
            x0 = std::min(x0, c.x), y0 = std::min(y0, c.y), x1 = std::max(x1, c.x), y1 = std::max(y1, c.y);
        }
        return x0 <= 0.5f && y0 <= 0.5f && x1 >= float(t.w) - 0.5f && y1 >= float(t.h) - 0.5f;
    };
    for (size_t k = 0; k < f.draws.size();) {
        const u16 on = f.draws[k].target;
        size_t to = k;
        bool alone = true;
        for (; to < f.draws.size() && f.draws[to].target == on; to++)
            alone &= f.draws[to].source == kNoSlot;
        if (const u32 key = targets_[on].key; key != 0 && key < 0x10000) {
            if (alone && begins(f.draws[k]))
                runs.push_back({k, to, on, on});
            else // the arena's screens, which show the picture itself: these stay where they are
                stay.push_back(on);
        }
        k = to;
    }
    if (runs.empty())
        return;
    for (const Run& r : runs)
        if (std::find(stay.begin(), stay.end(), r.was) != stay.end())
            return;
    for (const Run& r : runs) // what is read before it is made is the frame's before
        for (size_t k = 0; k < runs.front().from; k++)
            if (f.draws[k].source == r.was)
                return;
    for (size_t r = 0; r < runs.size(); r++) {
        u32 later = 0;
        for (size_t o = r + 1; o < runs.size(); o++)
            later += runs[o].was == runs[r].was;
        if (!later)
            continue;
        TargetSize own = targets_[runs[r].was];
        own.key |= later << 20, own.wipe = false;
        u16 k = 0;
        while (k < targets_.size() && targets_[k].key != own.key)
            k++;
        if (k == targets_.size())
            targets_.push_back(own), epoch_++;
        else
            targets_[k] = own;
        runs[r].now = k;
    }
    // They are a few, and late in the arena's picture: what comes before them stays where it is.
    sorted_.clear();
    for (const Run& r : runs)
        for (size_t k = r.from; k < r.to; k++)
            sorted_.push_back(f.draws[k]), sorted_.back().target = r.now;
    size_t r = 0, to = runs.front().from;
    std::vector<std::pair<u16, u16>> now; // where what was drawn to a target is, from here on
    for (size_t k = to; k < f.draws.size(); k++) {
        if (r < runs.size() && k == runs[r].from) {
            std::erase_if(now, [&](const auto& e) { return e.first == runs[r].was; });
            now.push_back({runs[r].was, runs[r].now});
            k = runs[r++].to - 1;
            continue;
        }
        Draw& d = f.draws[to++] = f.draws[k];
        for (const auto& [was, is] : now)
            if (d.source == was) {
                d.source = is;
                break;
            }
    }
    f.draws.resize(to);
    if (Draw* const at = f.draws.before(sorted_.size())) {
        std::copy(sorted_.begin(), sorted_.end(), at);
    } else { // more than there is room for
        sorted_.insert(sorted_.end(), f.draws.begin(), f.draws.end());
        f.draws.assign(sorted_.data(), sorted_.data() + sorted_.size());
    }
}

// A fight is drawn into a buffer of its own; that is copied to the screen, whole, and the bars, names and times go over the copy. The chip
// writes and reads the whole picture once more for it. When nobody reads the buffer after that, what goes over it is drawn into it, and it is
// shown. The buffer, or kNoSlot: it isn't so.
u16 Recorder::straight(Frame& f, u16 screen) {
    size_t at = 0;
    while (at < f.draws.size() && f.draws[at].target != screen)
        at++;
    if (at == f.draws.size())
        return kNoSlot;
    const Draw& d = f.draws[at];
    const u16 from = d.source;
    if (from == kNoSlot || from == screen || d.mesh || d.kind != Draw::kPicture || d.count != 6 || d.copy || d.blend || d.lift || d.test != 1 || d.fog || (d.mask & 7) != 7 || (d.tfx != 0 && d.tfx != 1) || d.half || d.fixed_alpha)
        return kNoSlot;
    const TargetSize &a = targets_[from], &b = targets_[screen];
    if (a.key != 0 || a.w != b.w || a.h != b.h || d.clip[0] > 0 || d.clip[1] > 0 || d.clip[2] < b.w || d.clip[3] < b.h)
        return kNoSlot;
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
    for (u32 k = 0; k < 6; k++) { // each pixel from its own place, to the half of one, and its colour as it is
        const Corner& c = f.corners[d.first + k];
        if (std::abs(c.s / c.q * float(a.w) - c.x) > 1 || std::abs(c.t / c.q * float(a.h) - c.y) > 1 || (d.tfx == 0 && (c.rgba & 0xFFFFFF) != 0x808080))
            return kNoSlot;
        x0 = std::min(x0, c.x), y0 = std::min(y0, c.y), x1 = std::max(x1, c.x), y1 = std::max(y1, c.y);
    }
    if (x0 > 1 || y0 > 1 || x1 < float(b.w) - 1 || y1 < float(b.h) - 1)
        return kNoSlot;
    bool made = false; // the buffer is all anew in this frame, so nothing of the last one's is looked at
    for (size_t k = 0; k < f.draws.size(); k++) {
        const Draw& o = f.draws[k];
        if (k < at) {
            if (o.target == from && !made) {
                if (o.mesh || o.kind != Draw::kPlain || o.blend || o.test != 1 || (o.mask & 7) != 7)
                    return kNoSlot;
                made = true;
            }
            if ((!made && o.source == from) || o.source == screen)
                return kNoSlot;
        } else if (k > at && (o.target != screen || o.source == from || (o.blend && (o.src == Draw::kDstAlpha || o.src == Draw::kLessDstAlpha || o.dst == Draw::kDstAlpha || o.dst == Draw::kLessDstAlpha)))) {
            return kNoSlot;
        }
    }
    if (!made)
        return kNoSlot;
    // The copy has a depth of its own, with nothing in it; the buffer has the scene's. For what tests it (the enemies' life in Tekken Force, which the scene
    // hid else) the copy's draw stays, as one that wipes the depth alone.
    if (std::any_of(f.draws.begin() + ptrdiff_t(at) + 1, f.draws.end(), [](const Draw& o) { return o.depth >= 2; })) {
        const u32 first = f.draws[at].first;
        Draw wipe;
        wipe.first = first, wipe.count = 6, wipe.mask = 0, wipe.depth = 1, wipe.depth_write = true, wipe.target = screen;
        std::copy(std::begin(f.draws[at].clip), std::end(f.draws[at].clip), wipe.clip);
        for (u32 k = 0; k < 6; k++)
            f.corners[first + k].z = 0;
        f.draws[at] = wipe;
    } else {
        f.draws.erase(f.draws.begin() + ptrdiff_t(at));
    }
    for (size_t k = at; k < f.draws.size(); k++) {
        Draw& o = f.draws[k];
        o.target = from;
        if (o.source == screen)
            o.source = from;
    }
    return from;
}

bool Recorder::may_be_small(const Draw& d) const {
    return look.small_mists && !d.depth_write && soft(d);
}

bool Recorder::soft(const Draw& d) const {
    // Not a wire or a leaf: what is cut out of its texture has edges to be seen.
    const bool fine = d.mesh && d.dst == Draw::kLessSrcAlpha && d.texture != kNoSlot && kept_[d.texture].cut;
    return !fine && d.blend && !d.subtract && (d.dst == Draw::kOne || d.dst == Draw::kLessSrcAlpha) && (d.src == Draw::kOne || d.src == Draw::kSrcAlpha || d.src == Draw::kZero) && d.depth >= 2 && !d.copy &&
           d.source == kNoSlot && !d.skin && !d.joint && (d.mask & 7) == 7 && targets_[d.target].key == 0 && targets_[d.target].depth;
}

// Where the area of a soft piece is kept: by its mesh and part, and how often that came before in this picture. Each is measured now and then, and at most a
// few in one picture. All of them, each time, took the console 3 to 7 ms (docs/HANDOFF.md, 2026-12-27). Not by their order: as the view turns pieces come and
// go, all after them were others, and the last ones, the arena's beams, had no turn.
Recorder::Area& Recorder::area_of(u64 key, bool& measure) {
    constexpr u32 kMost = 24, kAgain = 16; // in one picture; of those, known ones. The arena has some 500: all have their turn within kEvery
    constexpr int kEvery = 32;
    Area* a = &areas_[key];
    for (u64 nth = 1; a->seen == number_ && nth < 16; nth++)
        a = &areas_[key ^ nth << 58];
    a->seen = number_;
    measure = number_ - a->when >= kEvery && measured_ < (a->when < 0 ? kMost : kAgain);
    if (measure)
        a->when = number_, measured_++;
    return *a;
}

// How many pixels a triangle covers, about: its corners are put to the edges.
float Recorder::covers(const Draw& d, const TargetSize& on, const float (&x)[3], const float (&y)[3]) {
    float u[3], v[3];
    for (int c = 0; c < 3; c++)
        u[c] = std::clamp(x[c], 0.0f, float(on.w)), v[c] = std::clamp(y[c], 0.0f, float(on.h));
    const float turn = (u[1] - u[0]) * (v[2] - v[0]) - (u[2] - u[0]) * (v[1] - v[0]);
    return (d.away == 1 && turn < 0) || (d.away == 2 && turn > 0) ? 0 : std::abs(turn) / 2;
}

// How much of the picture a triangle covers, cut at its edges: a beam of light goes past the eye, and would be nothing if only whole ones counted.
float Recorder::shows(const Draw& d, const float (&at)[3][3]) {
    float now[2][8][3];
    size_t n = 3, turn = 0;
    std::memcpy(now[0], at, sizeof at);
    for (int side = 0; side < 4 && n; side++) { // -w <= x, x <= w, and so y; what is behind the eye is outside one of them
        const float (&from)[8][3] = now[turn];
        float (&to)[8][3] = now[turn ^= 1];
        const auto in = [&](const float* p) { return p[2] + (side & 1 ? -p[side >> 1] : p[side >> 1]); };
        size_t kept = 0;
        for (size_t k = 0; k < n; k++) {
            const float *a = from[k], *b = from[k + 1 == n ? 0 : k + 1];
            const float ia = in(a), ib = in(b);
            if (ia >= 0)
                std::memcpy(to[kept++], a, sizeof from[0]);
            if ((ia >= 0) != (ib >= 0))
                for (int i = 0; i < 3; i++)
                    to[kept][i] = a[i] + (b[i] - a[i]) * (ia / (ia - ib)), kept += i == 2;
        }
        n = kept;
    }
    float twice = 0;
    for (size_t k = 0; k < n; k++) {
        const float *a = now[turn][k], *b = now[turn][k + 1 == n ? 0 : k + 1];
        if (!(a[2] > 0) || !(b[2] > 0))
            return 0;
        twice += (a[0] * b[1] - b[0] * a[1]) / (a[2] * b[2]);
    }
    return (d.away == 1 && twice < 0) || (d.away == 2 && twice > 0) ? 0 : std::abs(twice) / 8; // the whole picture is 2 by 2
}

// Dust and spray lie over a seventh of the arena's picture, and over half of the Jungle's; the way to the small picture and back is as large as they are.
// Where one's corners are far beside the picture it is all of it, and a mesh's is not known.
// Whether a draw covers all of its target: its triangles are as large together as the box round them, which is all of it. (The game wipes the depth with
// upright stripes that touch.)
bool Recorder::levels(const Draw& d, const Corner* c, u32 count) const {
    const TargetSize& t = targets_[d.target];
    if (d.clip[0] > 0 || d.clip[1] > 0 || d.clip[0] + d.clip[2] < t.w || d.clip[1] + d.clip[3] < t.h || d.away || count > 600)
        return false;
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f, area = 0;
    for (u32 k = 0; k + 2 < count; k += 3) {
        for (u32 i = k; i < k + 3; i++)
            x0 = std::min(x0, c[i].x), x1 = std::max(x1, c[i].x), y0 = std::min(y0, c[i].y), y1 = std::max(y1, c[i].y);
        area += std::abs((c[k + 1].x - c[k].x) * (c[k + 2].y - c[k].y) - (c[k + 2].x - c[k].x) * (c[k + 1].y - c[k].y)) / 2;
    }
    const float all = (x1 - x0) * (y1 - y0);
    return x0 <= 0 && y0 <= 0 && x1 >= float(t.w) && y1 >= float(t.h) && area >= all * 0.9999f && area <= all * 1.0001f;
}

void Recorder::box_of(Draw& d, const Corner* corners, u32 count) {
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
    for (u32 c = 0; c < count; c++) {
        const Corner& at = corners[c];
        if (!(std::abs(at.x) < 30000 && std::abs(at.y) < 30000)) // a corner behind the view may be anywhere
            return;
        x0 = std::min(x0, at.x), x1 = std::max(x1, at.x), y0 = std::min(y0, at.y), y1 = std::max(y1, at.y);
    }
    box_of(d, x0, y0, x1, y1);
}

void Recorder::box_of(Draw& d, float x0, float y0, float x1, float y1) const {
    const TargetSize& t = targets_[d.target];
    const float to_end[4] = {std::clamp(std::floor(x0), 0.0f, float(t.w)), std::clamp(std::floor(y0), 0.0f, float(t.h)), std::clamp(std::ceil(x1), 0.0f, float(t.w)), std::clamp(std::ceil(y1), 0.0f, float(t.h))};
    for (int i = 0; i < 4; i++)
        d.box[i] = s16(to_end[i]);
}
void Recorder::box_of(Frame& f, size_t from, size_t to) {
    s16(&box)[4] = f.draws[from].box;
    for (size_t n = from + 1; n < to; n++)
        for (int i = 0; i < 4; i++)
            box[i] = i < 2 ? std::min(box[i], f.draws[n].box[i]) : std::max(box[i], f.draws[n].box[i]);
}

// Fog and light in many layers over each other cost the chip a whole picture for each (the foggy stage: up to nine of them). They are soft: such a run,
// where it is long enough to be worth leaving the target for, is drawn with half the pixels each way, behind what is nearer, and laid over the picture once.
void Recorder::small_ones(Frame& f) {
    const double worth = look.worth; // leaving the target and coming back is to write all of it and read it again, colours and depth
    // What a later draw blends by, the target's own alpha, has to be as the game leaves it.
    size_t from = 0;
    for (size_t k = 0; k < f.draws.size(); k++)
        if (const Draw& d = f.draws[k]; d.blend && (d.src == Draw::kDstAlpha || d.src == Draw::kLessDstAlpha || d.dst == Draw::kDstAlpha || d.dst == Draw::kLessDstAlpha))
            from = k + 1;
    f.stats.small = 0;
    for (size_t k = from; k < f.draws.size();) {
        if (!may_be_small(f.draws[k])) {
            k++;
            continue;
        }
        size_t to = k;
        double area = 0;
        for (size_t n = k; n < f.draws.size() && f.draws[n].target == f.draws[k].target; n++) {
            if (may_be_small(f.draws[n]))
                area += f.draws[n].area, to = n + 1;
            else if (!f.draws[n].little)
                break;
        }
        const TargetSize& t = targets_[f.draws[k].target];
        if (area >= worth * t.w * t.h) {
            // What is little goes before them all: each run is a way to the small picture and back.
            const auto at = f.draws.begin();
            k = size_t(std::stable_partition(at + ptrdiff_t(k), at + ptrdiff_t(to), [](const Draw& d) { return d.little; }) - at);
            // Bits of a mesh before or after sprites stay as large as they are: the box of a mesh is not known, and the whole picture would go there and back.
            if (look.boxes) {
                const auto bit = [&](const Draw& d) { return d.mesh && d.area < 0.01f * float(t.w) * float(t.h); };
                size_t a = k, b = to;
                while (a < b && bit(f.draws[a]))
                    a++;
                while (b > a && bit(f.draws[b - 1]))
                    b--;
                if (a < b && std::none_of(f.draws.begin() + ptrdiff_t(a), f.draws.begin() + ptrdiff_t(b), [](const Draw& d) { return d.mesh; }))
                    k = a, to = b;
            }
            for (size_t n = k; n < to; n++)
                f.draws[n].small = true, f.stats.small++;
            if (look.boxes)
                box_of(f, k, to);
        } else if (look.boxes && area >= 0.4 * t.w * t.h) {
            // The way there and back is as large as the run, so less than `worth` may do where it is deep.
            size_t a = k, b = to;
            while (a < b && f.draws[a].mesh)
                a++;
            while (b > a && f.draws[b - 1].mesh)
                b--;
            const auto at = f.draws.begin();
            if (a < b && std::all_of(at + ptrdiff_t(a), at + ptrdiff_t(b), [&](const Draw& d) { return !d.mesh && may_be_small(d); })) {
                box_of(f, a, b);
                const s16* const in = f.draws[a].box;
                double deep = 0;
                for (size_t n = a; n < b; n++)
                    deep += f.draws[n].area;
                if (in[2] <= t.w && in[3] <= t.h && in[2] > in[0] && in[3] > in[1] && deep >= 0.4 * t.w * t.h && deep >= 2.5 * (in[2] - in[0]) * (in[3] - in[1]))
                    for (size_t n = a; n < b; n++) {
                        f.draws[n].dense = true;
                        if (look.dense)
                            f.draws[n].small = true, f.stats.small++;
                    }
            }
        }
        k = to;
    }
}

// Fog behind a fighter, the fighter's hair, fog before it: each run was a way of its own to the small picture and back, which costs the chip more than what is
// drawn there (the foggy stage: 9 passes in place of 7). The second run is drawn on the first one's way, into a picture of its own, and laid over the hair
// where it belongs. The one thing it doesn't know is the depth the hair leaves: it lies over that too. Only for parts that blend, and few.
void Recorder::one_trip(Frame& f) {
    const auto& all = f.draws;
    const size_t n = all.size();
    for (size_t k = 0; k < n; k++) {
        if (!all[k].small)
            continue;
        size_t a = k;
        while (a < n && all[a].small && all[a].target == all[k].target)
            a++;
        size_t b = a;
        bool may = true;
        while (b < n && !all[b].small && may)
            may = all[b].target == all[k].target && all[b].blend && !all[b].copy && all[b].depth >= 2 && (all[b].skin || !all[b].depth_write) && b - a < 24, b++;
        size_t c = b;
        while (c < n && all[c].small && all[c].target == all[k].target)
            c++;
        if (may && b > a && c > b) {
            for (size_t i = b; i < c; i++)
                f.draws[i].second = true;
            f.draws[b - 1].lays = true;
            std::rotate(f.draws.begin() + ptrdiff_t(a), f.draws.begin() + ptrdiff_t(b), f.draws.begin() + ptrdiff_t(c));
            return; // there is one such picture
        }
        k = a - 1;
    }
}

void Recorder::end(const float fade[3], float amount, bool last_again) {
    Frame& f = *to_;
    shadows_first(f);
    small_ones(f);
    if (look.one_trip)
        one_trip(f);
    for (TargetSize& t : targets_)
        t.half = look.small_shadows && (t.key == 0x1DB || t.key == 0x1001DB || t.key == 0x15B); // the last: what the arena's screens show
    f.targets = targets_;
    const u16 now = target(Canvas::kScreen + 2 * u32(turn_), 640, 448, false);
    u16 last = kNoSlot;
    for (u16 k = 0; k < targets_.size(); k++)
        if (targets_[k].key == Canvas::kScreen + 2 * u32(1 - turn_))
            last = k;
    if (last_again && straight_ != kNoSlot) { // it is where this frame would be drawn: nothing is
        f.draws.clear();
        f.shown = straight_;
    } else if (last_again && last != kNoSlot) {
        f.shown = last;
    } else {
        straight_ = look.direct ? straight(f, now) : u16(kNoSlot);
        f.shown = straight_ != kNoSlot ? straight_ : now;
        turn_ = 1 - turn_;
    }
    for (int k = 0; k < 3; k++)
        f.fade[k] = fade[k];
    f.fade[3] = amount;
    f.shape = look.shape;
    to_ = nullptr;
}

} // namespace t4r
