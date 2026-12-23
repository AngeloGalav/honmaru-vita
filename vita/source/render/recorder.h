#pragma once

// The game's drawing, written down for the thread that has the graphics chip: the GS's states and corners as the core's painter gets
// them (honmaru's core/gs/draw.h) become corners in the chip's memory and a list of draws alike. The same work as honmaru's painter
// for the PC (ports/linux/render/gpu_painter.cpp), for a chip that is quick at what it has in silicon and slow at the rest: every
// texture stands alone, with the chip's own filter and repetition, and alphas are kept so that the GS's 128 is one.

#include <memory>
#include <unordered_map>
#include <vector>

#include "gs/draw.h"

namespace t4r {

// Of a triangle: a place in the target's pixels, a depth of 0 to 1, a colour, the texture's coordinates over q with one at its far side.
struct Corner {
    float x, y, z;
    u32 rgba;
    float s, t, q;
    u32 fog; // 0 to 255 in the lowest byte
};
// Of a sprite: the same without q and the fog, and the coordinates' limits: in 1/65535 of the texture.
struct SheetCorner {
    float x, y, z;
    u32 rgba;
    float s, t;
    u16 limit[4]; // least s, least t, most s, most t
};
static_assert(sizeof(Corner) == 32 && sizeof(SheetCorner) == 32);

constexpr u16 kNoSlot = 0xFFFF;

struct Draw {
    enum Kind : u8 { kPlain, kPicture, kSheet }; // no texture; one; one within limits (SheetCorner)
    enum Factor : u8 { kZero, kOne, kSrcAlpha, kLessSrcAlpha, kDstAlpha, kLessDstAlpha, kDstColour };
    u32 first = 0, count = 0; // corners
    // What a program is made for.
    Kind kind = kPlain;
    u8 tfx = 0;             // the GS's texture function: 0 times, 1 instead, 2 times and add, 3 the same with the texture's alpha
    bool own_alpha = false; // the texture's alpha counts
    bool fog = false;
    u8 test = 1;            // the alpha test: the GS's ATST, 1 none
    bool half = false;      // a target of 16 bits read as a texture: its alpha is one of two
    bool fixed_alpha = false; // the alpha put out is `fix`: the blend's factor
    bool lift = false;      // puts out `times` alone: the picture's own colour is what it multiplies
    // The rest of the state.
    bool blend = false, subtract = false, linear = false;
    Factor src = kOne, dst = kZero;
    u8 mask = 15;           // red 1, green 2, blue 4, alpha 8
    u8 depth = 0;           // the depth's test: 0 no depth, 1 always, 2 as near or nearer, 3 nearer
    bool depth_write = false;
    u8 wrap = 0;            // repeats: 1 along s, 2 along t
    u16 target = 0, source = kNoSlot, texture = kNoSlot; // `source`: a target as the texture
    bool copy = false;      // the source is the target itself: a copy of it as it is before the draw
    s16 clip[4] = {};       // x, y, w, h in the target's pixels
    float times[2] = {1, 0}; // the colour's factor: the first and the second times the alpha
    float ref = 0, fix = 0, alphas[2] = {};
    float fog_colour[3] = {};
    bool same(const Draw& o) const;
};

// A buffer that is drawn into.
struct TargetSize {
    u32 key = 0;
    int w = 0, h = 0; // pixels
    bool depth = false, wipe = false; // wipe: black at the frame's beginning
};
struct NewTexture {
    u16 slot;
    std::shared_ptr<const gs::Texture> tex;
    std::shared_ptr<const std::array<u32, 256>> pal;
    bool half; // at half its size
};

// A picture, written down. Corners are in memory of the chip's, `room` of them.
struct Frame {
    Corner* corners = nullptr;
    u32 room = 0, used = 0;
    std::vector<Draw> draws;
    std::vector<TargetSize> targets; // by their slots; they stay from frame to frame
    std::vector<NewTexture> made;
    std::vector<u16> dropped; // before `made`
    u16 shown = 0;            // the target to show
    float fade[4] = {};       // its colour and how much of it
    float shape = 0;          // width over height; 0: the screen's
    int number = 0;
    struct {
        u32 prims = 0, texels = 0, lost = 0;
    } stats;
};

class Recorder final : public gs::Painter {
public:
    struct Look {
        float shape = 16.0f / 9;
        int height = 544;                // the picture's own
        bool half_textures = false;
        enum Filter { kSmooth, kConsole, kSharp } filter = kSmooth;
    };
    Look look; // from the next begin() on

    void begin(Frame& to);
    void end(const float fade[3], float amount, bool last_again); // last_again: the picture before this one is shown
    void paint(const gs::DrawState& state, std::span<const gs::Prim> prims) override;
    size_t texture_bytes() const { return bytes_; }

private:
    struct Kept { // a texture of the chip's
        std::shared_ptr<const gs::Texture> tex;
        std::shared_ptr<const std::array<u32, 256>> pal;
        u64 key = 0;
        size_t bytes = 0;
        int last = 0; // the frame it was used in
        u8 low = 0, high = 255; // its alphas
        bool used = false;
    };
    struct Indices {
        std::array<u64, 4> bits{}; // the palette's colours it has
        int last = 0;
    };
    u16 target(u32 key, int w, int h, bool depth);
    u16 texture(const gs::DrawState& d);
    void make_room();
    float across(float x) const { return x * scale_x_; }
    float down(float y) const { return y * scale_y_; }

    Frame* to_ = nullptr;
    int number_ = 0;
    float scale_x_ = 1.5f, scale_y_ = 544.0f / 448; // pixels to one of the GS's
    int turn_ = 0; // which of the two screens is drawn
    bool now_half_ = false;
    std::vector<TargetSize> targets_;
    std::vector<Kept> kept_;
    std::vector<u16> free_;
    std::unordered_map<u64, u16> by_key_;
    std::unordered_map<u64, Indices> indices_;
    size_t bytes_ = 0;
};

} // namespace t4r
