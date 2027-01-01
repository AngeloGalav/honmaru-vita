#pragma once

// The game's drawing, written down for the thread that has the graphics chip: the GS's states and corners as the core's painter gets
// them (honmaru's core/gs/draw.h) become corners in the chip's memory and a list of draws alike. The same work as honmaru's painter
// for the PC (ports/linux/render/gpu_painter.cpp), for a chip that is quick at what it has in silicon and slow at the rest: every
// texture stands alone, with the chip's own filter and repetition, and alphas are kept so that the GS's 128 is one.

#include <map>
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

// The models' meshes (gs/mesh.h): their corners in memory of the chip's, written once and staying, and the order of their triangles in the
// processor's. A corner's number in `order` counts from the beginning of its 65,536. A frame has the order of what it draws (Frame::order).
struct Meshes {
    static constexpr u32 kPart = 65536;
    gs::MeshCorner* corners = nullptr;
    // The parts are filled in turn. What the game still draws of the next one is copied into the one being filled, a little
    // a frame, and the next is begun again when the chip has done with it.
    static constexpr u32 kParts = 4;
    std::vector<u16> order[kParts];
    // The same once more in memory of the chip's, where Frame::order has it too: what does not change is drawn from there, without a copy in each picture.
    // A part has room for so many; what is over that is copied into the picture's.
    static constexpr u32 kFixed = 196608;
    u16* fixed = nullptr;
    u32 parts = 0; // room: so many times 65,536 corners
    u32 part = 0, used = 0, begun = 0; // the one being filled, its corners, and how many have been begun since the first
    u32 most = kPart; // of a part, to be used: less to try the turns
    // After them, as one part more: the meshes of one picture only (gs::Mesh::moving: skirts), a place for each of the pictures that are under way.
    static constexpr u32 kMoving = 8192, kPictures = 4;
    u32 moving = 0; // the part's number, or 0: there is none
};
// A fighter's batch: its bones, three rows each to be multiplied with a place and one, and its lights in the colours' scale.
struct Skin {
    float bone[3 * gs::MeshSkin::kBones][4];
    float light[3][4], colour[3][4], ambient[4], towards[4]; // light: by the normal's x, y and z; ambient's fourth and towards': the mirror's offset
    u32 bones = 0;
};
// Where a mesh is drawn: its place in the target's own space, and what goes with the instance.
struct Place {
    float row[4][4];
    float lit[4]; // the fog, and that by w; the alpha's factor; the depth of one
};

struct Draw {
    enum Kind : u8 { kPlain, kPicture, kSheet }; // no texture; one; one within limits (SheetCorner)
    enum Factor : u8 { kZero, kOne, kSrcAlpha, kLessSrcAlpha, kDstAlpha, kLessDstAlpha, kDstColour };
    u32 first = 0, count = 0; // corners; of a mesh, places in Frame::order
    bool mesh = false, backdrop = false; // backdrop: farthest
    u16 place = 0, part = 0; // of a mesh: in Frame::places, and which 65,536 corners
    u8 away = 0; // of a mesh: the side VU1 leaves out, as the GS would never get it: 0 none, 1 OpenGL's back, 2 its front
    bool skin = false, mirror = false; // a fighter's
    bool joint = false; // of two bones a corner, each with a place of its own (gs::MeshPair): `hold` is in Frame::joints
    bool flat = false;  // of those: a silhouette
    // Of a part that is lit or mirrors (gs::MeshShade): `hold` is in Frame::lamps.
    u8 env = 0;    // the texture's place: 0 its own, 1 a mirror's, 2 by the normal as it is seen, 3 round a sphere
    u8 thrown = 0; // gs::MeshShade::thrown
    bool lamp = false; // lit
    bool shaded() const { return env || thrown || lamp; }
    u8 shine = 0; // gs::MeshPart::shine
    u16 hold = 0; // in Frame::skins
    float power[2] = {}; // of the shine, and its strength
    float map[4] = {1, 1, 0, 0}; // of a mesh: its s and t times the first two and the others
    // What a program is made for.
    Kind kind = kPlain;
    u8 tfx = 0;             // the GS's texture function: 0 times, 1 instead, 2 times and add, 3 the same with the texture's alpha
    bool gs_alpha = false; // a texture's alpha, of which 128 is one; a target's is one at one
    bool own_alpha = false; // the texture's alpha counts
    bool fog = false;
    bool floats = false;    // the program's sums on the colours in whole floats, as before 2026-12-26: to compare with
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
    bool levels = false;    // leaves one depth on all of the target: what was there before doesn't count any more (Screen::plan)
    u8 wrap = 0;            // repeats: 1 along s, 2 along t
    u16 target = 0, source = kNoSlot, texture = kNoSlot; // `source`: a target as the texture
    float area = 0;         // pixels of the target it covers, about, of what `small` could be: what is behind others too
    s16 box[4] = {0, 0, 32767, 32767}; // of soft sprites, and then of all of a small run in its first: where they lie, x and y, least and most, in the target's pixels
    bool small = false;     // of a run that is drawn into a smaller picture first, which then goes over this one (Recorder::small_ones)
    bool second = false;    // small, and of a run that goes over what comes after it in the list: into a small picture of its own, on the same way there
    bool lays = false;      // after this one that picture is laid over the target (Recorder::one_trip)
    bool dense = false;     // of a run too small for that, but many layers over a small part of the picture (Look::dense); its first has the box
    bool little = false; // leaves a depth between soft pieces, and covers next to nothing (Recorder::small_ones)
    bool copy = false;      // the source is the target itself: a copy of it as it is before the draw
    bool again = false;     // no new one: the picture as the copy before had it. All pieces of a sword's trail see the same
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
    bool half = false; // has half as many pixels each way; all that is drawn there is told as if it had them all
};
struct NewTexture {
    u16 slot;
    std::shared_ptr<const gs::Texture> tex;
    std::shared_ptr<const std::array<u32, 256>> pal;
    bool half; // at half its size
    bool smooth; // of the 2D layers
};

// What lights a model and what it mirrors: gs::ModelAt's, the colours in the colours' scale.
struct Lamps {
    float world[4][4], view[4][4], lamps[3][4], lights[4][4];
};
// The bones of a thing of two a corner: seven rows each, as the game has them, and its light in the colours' scale.
struct Joint {
    float row[gs::MeshJoints::kBones * gs::MeshJoints::kRows][4];
    float hue[3][4], ambient[4];
    u32 bones = 0;
};

// A picture's draws: a vector with some room before its first, for what is to go before them all.
class Draws {
public:
    static constexpr size_t kFront = 64;
    void clear() { all_.resize(kFront), from_ = kFront; }
    size_t size() const { return all_.size() - from_; }
    bool empty() const { return size() == 0; }
    Draw* begin() { return all_.data() + from_; }
    Draw* end() { return all_.data() + all_.size(); }
    const Draw* begin() const { return all_.data() + from_; }
    const Draw* end() const { return all_.data() + all_.size(); }
    Draw& operator[](size_t k) { return begin()[k]; }
    const Draw& operator[](size_t k) const { return begin()[k]; }
    const Draw* data() const { return begin(); }
    Draw& front() { return *begin(); }
    const Draw& front() const { return *begin(); }
    Draw& back() { return all_.back(); }
    const Draw& back() const { return all_.back(); }
    void push_back(const Draw& d) { all_.push_back(d); }
    void erase(const Draw* at) { all_.erase(all_.begin() + (at - all_.data())); }
    void resize(size_t n) { all_.resize(from_ + n); }
    void assign(const Draw* from, const Draw* to) { all_.resize(kFront), from_ = kFront, all_.insert(all_.end(), from, to); }
    void assign(size_t n, const Draw& d) { all_.resize(kFront), from_ = kFront, all_.insert(all_.end(), n, d); }
    Draw* before(size_t n) { return n <= from_ ? from_ -= n, begin() : nullptr; } // so many more at the front, to be written; null: no room

private:
    std::vector<Draw> all_ = std::vector<Draw>(kFront);
    size_t from_ = kFront;
};

// A picture, written down. Corners are in memory of the chip's, `room` of them, and so is the order of the meshes' triangles: each draw's
// begins at 32 bytes, as kh1-vita has them. Whether the chip needs that is not known.
struct Frame {
    static constexpr u32 kOrderStep = 16;
    Corner* corners = nullptr;
    u32 room = 0, used = 0;
    u16* order = nullptr; // the meshes' that stay (Meshes::fixed), then the pictures': this one's own from order_from on, up to order_room
    u32 order_from = 0, order_room = 0, order_used = 0;
    Draws draws;
    std::vector<Place> places;
    std::vector<Skin> skins;
    std::vector<Joint> joints;
    std::vector<Lamps> lamps;
    std::vector<TargetSize> targets; // by their slots; they stay from frame to frame
    std::vector<NewTexture> made;
    std::vector<u16> dropped; // before `made`
    u16 shown = 0;            // the target to show
    float fade[4] = {};       // its colour and how much of it
    float shape = 0;          // width over height; 0: the screen's
    int number = 0;
    u32 game_us = 0, gs_us = 0; // what it took the threads before this one
    bool two = false; // it stands for two fields: the 30 fps lock
    struct {
        u32 prims = 0, texels = 0, lost = 0;
        u32 meshes = 0; // triangles of meshes
        u32 small = 0;  // draws into the small picture
        u32 strips = 0; // of the prims, those that came as a strip
    } stats;
};

// What is known by a number, all in one piece: std::unordered_map's things lie about in the memory, and each step to one is a wait for it.
template <class V>
class Table {
public:
    size_t size() const { return used_; }
    V* find(u64 key) {
        for (size_t at = place(key);; at = (at + 1) & (all_.size() - 1))
            if (all_[at].key == named(key))
                return &all_[at].value;
            else if (!all_[at].key)
                return nullptr;
    }
    V& operator[](u64 key) { // good until another is put in
        if (V* const there = find(key))
            return *there;
        if (used_ * 2 >= all_.size())
            again(all_.size() * 2, [](const V&) { return true; });
        used_++;
        Slot& to = free_for(key);
        to = {named(key), {}};
        return to.value;
    }
    template <class F>
    void erase_if(F goes) { again(all_.size(), [&](const V& v) { return !goes(v); }); }

private:
    struct Slot {
        u64 key = 0; // 0: none
        V value{};
    };
    static u64 named(u64 key) { return key ? key : ~0ull; }
    size_t place(u64 key) const { return size_t((named(key) * 0x9E3779B97F4A7C15ull) >> 32) & (all_.size() - 1); }
    Slot& free_for(u64 key) {
        size_t at = place(key);
        while (all_[at].key)
            at = (at + 1) & (all_.size() - 1);
        return all_[at];
    }
    template <class F>
    void again(size_t size, F stays) {
        std::vector<Slot> old(size);
        old.swap(all_), used_ = 0;
        for (const Slot& s : old)
            if (s.key && stays(s.value))
                free_for(s.key) = s, used_++;
    }
    std::vector<Slot> all_ = std::vector<Slot>(1024); // always a power of two
    size_t used_ = 0;
};

class Recorder final : public gs::Painter {
public:
    struct Look {
        float shape = 16.0f / 9;
        int height = 544;                // the picture's own
        bool half_textures = false;
        enum Filter { kSmooth, kConsole, kSharp } filter = kSmooth;
        int models = 0; // 0 all as meshes; 1 the stage alone, 2 the fighters alone, 3 none: the others as strips
        bool halves = true;     // the programs' sums on the colours in halves; false: in floats
        bool unseen = false;    // the second draw of a pair too when all it does is to put nothing over what is there
        bool flats = true;      // droplets, dust and sparks straight from the scene (gs::Painter::flats)
        bool leads = true;      // see-through layers the processor places go four steps of depth nearer, over what the chip places
        bool beds = true;       // and the depth they leave goes farther by itself, for what lies on them next
        bool stacks = true;     // a small layer goes over that of another model on the same place
        bool throws = true;     // the thrown shadows at all; false: to see whether the black shapes on the console are theirs
        bool tight = true;      // a thrown shadow asks only the pixels it can fall on, not all of the ground
        bool solid = true;      // the core takes what is solid out of the stage's blended models (gs::Painter::solids); asked when a model is first seen
        bool gathers = false; // soft pieces with something little between them are one run for small_mists: slower on the console (docs/HANDOFF.md, 2026-12-28)
        bool dense = false; // runs under `worth` are drawn small too where they are deep: not measured on the console yet
        float worth = 1.6f; // from how many pictures of soft pieces small_mists draws them small
        bool one_trip = true; // two small runs with only a fighter's see-through parts between them are drawn on one way to the small picture
        bool boxes = true;  // the way to the small picture and back is as large as what is drawn there; false: the whole picture
        bool bakes = true;  // what is only added has its strength in its corners' colours: a hit's sparks are one draw
        bool moving = true; // takes the skirts' meshes too (gs::Painter::moving)
        bool rows = true;       // a stage's neighbours come as one mesh, made on the VS screen (gs::Painter::rows)
        bool packs = true;      // takes textures of several in full colour, packed (gs::Painter::packs)
        bool leaves_out = true; // does not get what lies wholly beside the picture (gs::Painter::leaves_out)
        bool joins = true;      // and may join what is drawn alike (gs::Painter::joins)
        bool direct = true; // what goes over a fight's picture is drawn into it (Recorder::straight); false: into a copy, as the game has it
        bool small_shadows = true; // the silhouettes of the thrown shadows with half the pixels each way
        bool small_mists = true;   // fog and light in many layers too, where they cover much (small_ones)
        bool lifts = true; // a layer that multiplies what is under it is one draw, and leaves no depth of its own
        bool cuts = true; // what is cut out of its texture is one draw (Kept::cut); false: two, as the game has it
    };
    Look look; // from the next begin() on

    void begin(Frame& to);
    void end(const float fade[3], float amount, bool last_again); // last_again: the picture before this one is shown
    void paint(const gs::DrawState& state, std::span<const gs::Prim> prims) override;
    bool strip(const gs::DrawState& state, const Strip& s) override;
    bool takes_flats() override { return look.flats; }
    bool flats(const gs::DrawState& state, const Flats& f) override;
    bool takes(const std::shared_ptr<const gs::Mesh>& mesh) override;
    bool blocks() override { return true; }
    bool packs() override { return look.packs; }
    bool rows() override { return look.rows; }
    bool shades(const gs::MeshShade& shade) override;
    bool silhouettes() override { return true; }
    bool solids() override { return look.solid; }
    bool joins() override { return look.joins; }
    void mesh(const gs::DrawState& state, const gs::Mesh& mesh, const gs::MeshPart& part, const gs::MeshPlace& place) override;
    bool leaves_out() override { return look.leaves_out; }
    bool moving() override { return look.moving && meshes.moving; }
    void left_out(const gs::DrawState& state, const gs::Mesh& mesh, const gs::MeshPart& part, const gs::MeshPlace& place) override;
    // A coming fight's, during the VS screen: to the chip with the picture that is written now.
    void prepare(const std::shared_ptr<const gs::Texture>& tex, const std::shared_ptr<const std::array<u32, 256>>& pal) override;
    Meshes meshes; // the room there is for them; none: they come as strips
    size_t texture_bytes() const { return bytes_; }

private:
    struct Kept { // a texture of the chip's
        std::shared_ptr<const gs::Texture> tex;
        std::shared_ptr<const std::array<u32, 256>> pal;
        u64 key = 0;
        size_t bytes = 0;
        int last = 0; // the frame it was used in
        u8 low = 0, high = 255; // its alphas
        bool cut = false; // leaves and the like: a shape cut out, whole inside and clear outside, with a thin edge between
        bool used = false;
    };
    struct Indices {
        std::array<u64, 4> bits{}; // the palette's colours it has
        int last = 0;
    };
    struct Ready {
        Draw draw;
        struct {
            float su = 1, sv = 1, ou = 0, ov = 0, limit_u = 0, limit_v = 0; // s and t to the texture's: times the one, less q times the other
        } map;
        bool passes = true, fails = false; // the alpha test, for some of it
        u8 mask = 15;
    };
    bool ready(const gs::DrawState& d, int low, int high, Ready& r);
    // The same, kept from the last time for a mesh's: null when there is nothing to draw.
    struct Noted {
        Ready ready;
        int low, high;
        u32 epoch;
        bool draws;
    };
    const Ready* noted(const gs::DrawState& d, int low, int high);
    std::vector<Noted> noted_;
    u32 epoch_ = 1, noted_since_ = 1; // epoch_: another each time the targets or the textures' places change
    std::shared_ptr<const gs::Texture> copied_; // what the last copy of a target was made for, and which target
    u16 copied_to_ = kNoSlot;
    void write(const gs::DrawState& d, const Ready& r, u32 first, u32 count);
    // A paint's corners until they are whole: the chip's memory is not cached, and to read them there again is slow.
    std::vector<Corner> made_;
    struct Stacked {
        float x, y, z, step; // in the GS's pixels and steps of depth
        u32 number;          // of the picture
    } stacked_[8] = {};
    u32 stacked_next_ = 0;
    std::vector<Corner> bed_; // write(): the corners that leave the depth of what goes nearer
    std::vector<u32> flat_kept_; // flats(): the first corners of the shapes that are to be drawn
    template <class Shapes> void shapes(const gs::DrawState& d, const Shapes& prims);
    Corner* corners_for(u32 n) { return made_.size() < n ? made_.resize(n), made_.data() : made_.data(); }
    size_t last_n_ = 0; // how many draws the last write() that drew was
    u16 target(u32 key, int w, int h, bool depth);
    u16 texture(const std::shared_ptr<const gs::Texture>& tex, const std::shared_ptr<const std::array<u32, 256>>& pal, bool smooth);
    void shadows_first(Frame& f);
    bool levels(const Draw& d, const Corner* corners, u32 count) const;
    // Where the GS's pixel n begins on the picture, and which place of the GS's the middle of the picture's pixel there is: worked out once for a size of
    // the picture. A sprite's sides are such; of a splash there are hundreds.
    struct Snap {
        float at, back;
    };
    static constexpr int kSnapFrom = -1024, kSnaps = 3072;
    std::vector<Snap> snaps_[2]; // across, down
    float snapped_[2] = {};      // for these scales
    void snap();
    float bounds_[4] = {};  // of the sprites paint() has just made: x and y, least and most
    bool bounded_ = false;  // they are known
    void box_of(Draw& d, const Corner* corners, u32 count);
    void box_of(Draw& d, float x0, float y0, float x1, float y1) const;
    void box_of(Frame& f, size_t from, size_t to); // of a small run
    void small_ones(Frame& f);
    void one_trip(Frame& f);
    bool may_be_small(const Draw& d) const;
    bool soft(const Draw& d) const; // the same, but for the depth it may leave
    struct Area { // a soft piece's: Draw::area
        float area = 0;
        int when = -1000, seen = -1; // the pictures it was measured in and last met in
    };
    Area& area_of(u64 key, bool& measure); // the next one's
    Table<Area> areas_;
    u32 measured_ = 0;
    float step_of(const gs::DrawState& d, bool leaves_depth, const gs::Mesh& m, const gs::MeshPart& part, const gs::MeshPlace& place);
    static void alphas_of(const gs::Mesh& m, const gs::MeshPart& part, const gs::MeshPlace& place, int& low, int& high);
    static float covers(const Draw& d, const TargetSize& on, const float (&x)[3], const float (&y)[3]);
    static float shows(const Draw& d, const float (&at)[3][3]);
    std::vector<Draw> sorted_;
    void make_room();
    // What lies on a target, from 0 to 1, when that is nothing but silhouettes on clear ground.
    struct Cast {
        bool known = false;
        float x0 = 1, y0 = 1, x1 = 0, y1 = 0;
        u32 last = ~0u; // the last thing that is in it
    };
    std::vector<Cast> casts_; // by the targets' slots, in this frame
    void cast(u16 target, const gs::Mesh& m, const Joint& bones, const Place& p, u32 whose);
    // Boxes round what doesn't change of a mesh, made once: round each eight triangles of a part that shadows fall on, and round each bone's corners.
    struct Box {
        float mid[3], half[3];
        u32 bone;
    };
    std::map<std::pair<u64, u32>, std::vector<Box>> boxes_; // by the mesh, and the part's first place or ~0 for the bones
    std::vector<Box> once_[2];
    const std::vector<Box>& boxes(const gs::Mesh& m, const gs::MeshPart* part);
    bool reach(const Cast& from, const gs::Mesh& m, const gs::MeshPart& part, const float (&view)[4][4], const float (&map)[4], const float (&row)[4][4], const TargetSize& on, s16 (&clip)[4]);
    float across(float x) const { return x * scale_x_; }
    float down(float y) const { return y * scale_y_; }

    struct Put { // a mesh in `meshes`
        u32 part = 0, corner = 0, order = 0;
        u32 bones = 0; // of two a corner: how many it knows
        u32 firsts = ~0u; // where its parts' begin in firsts_
    };
    Table<Put> put_;
    std::vector<u64> firsts_[Meshes::kParts]; // of each part of the meshes there: a number made of its first corner's place
    static u64 first_of(const gs::Mesh& m, const gs::MeshPart& part);
    std::vector<std::pair<u64, Put>> moving_; // of this picture
    u32 moving_used_ = 0;
    bool put_moving(const gs::Mesh& m);
    static void with_normals(const gs::Mesh& m, gs::MeshCorner* to);
    u64 last_put_ = 0; // the mesh asked for last, and where it is
    Put last_{};
    static constexpr u32 kMoved = 4096; // corners copied out of the next part a frame, or one mesh
    int part_last_[Meshes::kParts] = {-9, -9, -9, -9}; // the last picture that drew from each
    u32 moved_ = 0; // in this frame
    bool full_ = false; // no room, and the chip may still draw from the next part: nothing more is drawn from it
    bool put(const gs::Mesh& m);
    float over_[4][4] = {}; // where the last mesh was put, and how many see-through layers have left their depth there
    u32 layers_ = 0, over_id_ = 0;
    u64 over_key_ = 0; // of over_
    // How often a see-through layer has left its depth on a surface, in this frame: a table that is never cleared or allocated for it, as a frame's
    // entries carry its number.
    struct Surface {
        u64 key = 0;
        u32 number = 0, times = 0;
    };
    std::vector<Surface> surfaces_ = std::vector<Surface>(1024); // always a power of two
    u32 surfaces_used_ = 0;
    u32 layer_on(u64 key); // how often before, and counts it
    u32 joint_id_ = ~0u, lamps_id_ = ~0u; // the last of `joints` and of `lamps`: whose
    const gs::MeshSkin* skin_ = nullptr; // the last of `skins`
    u64 skin_mesh_ = 0;
    Frame* to_ = nullptr;
    int number_ = 0;
    float scale_x_ = 1.5f, scale_y_ = 544.0f / 448; // pixels to one of the GS's
    // A GS pixel is lit where its corner is in, the chip's where its middle is: all goes on by half a pixel. Then the picture's own edges lie
    // on the middles of the first ones, and the rounding of 2 / 649 left the first column out. A little less, where the picture is scaled anyway.
    float mid_x_ = 0.5f, mid_y_ = 0.5f;
    int turn_ = 0; // which of the two screens is drawn
    u16 straight(Frame& f, u16 screen);
    u16 straight_ = kNoSlot; // where the last picture is, when it is in no screen
    bool now_half_ = false;
    int now_filter_ = -1;
    std::vector<TargetSize> targets_;
    std::vector<Kept> kept_;
    std::vector<u16> free_;
    std::unordered_map<u64, u16> by_key_;
    std::unordered_map<u64, Indices> indices_;
    size_t bytes_ = 0;
};

} // namespace t4r
