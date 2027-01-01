#pragma once

// Draws what the recorder wrote down, with OpenGL ES 2: vitaGL on the console, any driver on a PC (tools/view.cpp). All of it on one
// thread, the one that calls open().

#include <atomic>
#include <deque>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

#include "render/recorder.h"
#include "render/texels.h"

namespace t4r {

class Screen {
public:
    static constexpr int kWidth = 960, kHeight = 544;
    // The compiler of the console's programs keeps what it makes in this folder; empty: nowhere.
    bool open(const std::string& programs, std::string& err);
    // Memory of the chip's for `frames` pictures' corners, and for the order of their meshes.
    bool room(Frame* frames, int n, u32 corners, u32 order);
    bool room(Meshes& m, u32 parts); // and for the meshes: parts of 65,536 corners
    void draw(const Frame& frame); // into its targets, and then to the screen
    // A picture made elsewhere, over the whole of `shape` (0: the screen's).
    // `px` null: the last one again. `dark`: 0 as it is, 1 black.
    void draw_pixels(const u32* px, int w, int h, float shape, bool cut, float dark = 0);
    // For testing: what the chip makes of some of the picture's models, in the log (check.cpp). The number that came out wrong.
    u32 check(const Frame& frame, const std::function<void(const char* name, int w, int h, const u32* px)>& keep);
    // For measuring: what the parts of the picture cost the chip, in the log (chip.cpp). It takes some ten seconds.
    void cost(const Frame& frame);
    // For testing: which draws change a row of the picture, each left out in turn, with their numbers (blame.cpp).
    void blame(const Frame& frame, int row, const std::function<void(const std::string& name, const void* data, size_t bytes)>& keep);
    static std::string sort_of(const Draw& d, const Frame& frame); // what sort of layer it is, in words
    // For testing, after draw(): keeps a picture with something black that neither the one before nor the next has.
    void flashes(const Frame& frame, const std::function<void(const char* name, int w, int h, const u32* px)>& keep);
    struct {
        u32 draws = 0, scenes = 0, corners = 0, programs = 0;
        u32 clips = 0, turns = 0; // how often the scissor was set, and the program changed
        u32 numbers = 0; // bytes of the programs' own numbers given to the chip: they go through a ring of vitaGL's that nobody waits for
        u32 tests = 0; // draws whose program can throw pixels away, which costs the chip its hidden-surface removal
        u32 read = 0, kept = 0, passes = 0, missed = 0; // passes of the chip over a target with a depth; those that read it, that keep it; that would have to and can't
        u32 made = 0, making_us = 0, programs_us = 0; // new textures, and the time for them and for new programs
        u32 before_us, stall_us, stalls; // with `beside`: before the first draw; between two draws where that took more than kStall, and how often
    } stats;
    static constexpr u32 kStall = 200; // us
    std::function<u32()> beside; // for measuring: how long another thread has had this one's core, us, counted on
    bool keeps = true; // a program change leaves what is not the program's as it is, and its own numbers as they were. False as before 2026-12-26: all anew
    bool sheds = true; // a target's depth is not read from the memory when nothing asks for it, nor written there when nothing will. False: always both
    bool spoils = false; // for testing, on a PC: what was not kept is made wrong
    bool lean = true;  // no setting of a corner's layout, of blending or of the depth's test that is so already, and a place in one call. False as before, to compare
    int small_shift = 2; // of the picture for Draw::small: 1 half as wide and high, 2 a quarter (Angelo, 2026-12-30: no difference to be seen)
    // For testing: each picture made small, to hold a console's against a PC's of the same fight (tools/watch.py). The room is made beforehand; a
    // picture is 16 bits a pixel, the first two of them its number.
    struct Watch {
        static constexpr int kW = 120, kH = 68;
        std::vector<u16> px;
        std::atomic<u32> n{0};
        void room(u32 pictures) { px.resize(size_t(kW) * kH * pictures); }
    };
    Watch* watch = nullptr;
    std::vector<u32>* counts = nullptr; // on a PC with a desktop's OpenGL (view --cover): the pixels each draw puts out, after the depth's test
    int smaller_by = 0; // on the console: so many levels smaller than the chip would take of a texture that has them. To measure what their size costs
    bool timed = false; // the next picture draw by draw, in the log
    u32 since_ = 0;
    bool skip_tests = false; // to measure that cost: everything is drawn whole, with holes filled

private:
    void note(unsigned tex, u32 number);
    static constexpr u32 kNotes = 4; // the chip is done with a picture when three more have begun
    struct {
        unsigned fbo = 0, tex = 0;
        u32 number = 0;
        bool full = false;
    } notes_[kNotes];
    u32 noted_ = 0;
    struct Target {
        u32 key = 0;
        int w = 0, h = 0;
        unsigned fbo = 0, tex = 0, depth = 0;
        int shift = 0; // it has so many times half the pixels each way: w and h are what is told of it
        bool fresh = true;
        bool asked = true;  // the picture before began with the depth of the one before that
        bool holds = true;  // its depth was kept when it was last left
        bool slow = false; // not in the video memory
    };
    struct Program {
        unsigned id = 0;
        mutable const Draw* last = nullptr; // the last drawn with it, in the run `run`: its numbers are still there
        mutable u32 run = 0;
        u32 vertex_bytes = 0, fragment_bytes = 0; // of its numbers, given again whenever one of them changes
        int rows = 1; // of a mesh's place, how many of its five rows one call gives
        int size = -1, tint = -1, times = -1, more = -1, fog = -1, alphas = -1, picture = -1, row[4] = {-1, -1, -1, -1}, lit = -1, map = -1, bone = -1, light = -1, hue = -1, ambient = -1, towards = -1, power = -1, world = -1, view = -1;
    };
    struct Texture {
        unsigned id = 0;
        bool linear = false;
        u8 wrap = 0;
        bool mips = false;
    };
    bool indexed(Texture& t, const NewTexture& n);
    bool packed(Texture& t, const gs::Texture& from);
    void smaller(Texture& t, const NewTexture& n);
    std::deque<NewTexture> without_; // textures that have no smaller ones yet
    Shaper shaper_;
    const Program& program(const Draw& d);
    unsigned link(const std::string& vertex, const std::string& fragment, const char* const* names, std::string& err);
    unsigned compile(bool fragment, const std::string& text, std::string& err);
    void make(Target& t, const TargetSize& want, int shift = -1);
    void drop(Target& t);
    void targets(const Frame& f);
    void textures(const Frame& f);
    static void plain_depth(bool on);
    void bind(const Target& t);
    void quad(unsigned tex, bool linear, float x, float y, float w, float h, float u, float v, const float* fade); // in the bound target
    void show(unsigned tex, float shape, bool cut, const float* fade);

    bool one_by_one_ = false;
    u32 run_ = 0; // draw() calls
    int smaller_now_ = 0; // what the textures have been told
    bool one_texture_ = false; // cost(): a small one in every texture's place
    unsigned small_ = 0;
    std::string programs_;
    void beforehand();
    void remember();
    std::unordered_map<u32, Program> made_;
    struct Near {
        u32 key = 0;
        const Program* program = nullptr;
    } near_[256]; // the last ones of `made_`, found at once
    u32 whole_ = 0, places_ = 0; // the programs of meshes, and those whose place goes in one call
    int rows_ = 1; // of the program of corners compiled last: Program::rows
    size_t written_ = 0; // of `made_`, in the list for the next start
    std::vector<Target> targets_;
    Target copy_;
    Target less_;             // what fog and light are drawn into first (Draw::small)
    Target more_;             // and a second run of them on the same way (Draw::second)
    unsigned seen_ = 0;       // a texture that is the depth of the target they go over
    Program shrink_, lay_;    // the depth of four pixels to one; the small picture over the other
    enum Plan : u8 { kOld = 1, kNext = 2, kKept = 4, kEnds = 8 }; // of each draw: the depth before it still counts; after it; the pass that begins with it keeps its own; it is the last of its pass
    std::vector<u8> plan_;
    std::vector<u8> live_;
    void plan(const Frame& f);
    void bind(Target& t, bool old, bool kept); // old: the depth it has still counts; kept: will still when the chip leaves it
    void begin_small(Target& t, const s16 (&box)[4], bool second = false);
    void lay_small(Target& t, bool old, bool kept);
    void lay(const Target& small, const float (&box)[4]);
    void corners_of_all(const Program&, const float (&in)[4]); // all of the target, or a part: from and to, of one // a quad over all of the target
    float laid_box_[4] = {0, 0, 1, 1}, more_box_[4] = {0, 0, 1, 1}, begun_box_[4] = {0, 0, 1, 1}; // of the small run that is drawn
    std::vector<Texture> textures_;
    std::vector<u32> texels_;
    const Meshes* meshes_ = nullptr;
    u16* orders_ = nullptr; // the meshes' that stay, then the pictures'
    unsigned corners_ = 0, mesh_[4] = {}, order_ = 0, quad_ = 0, plain_ = 0;
    Program show_;
    int plain_w_ = 0, plain_h_ = 0;
};

} // namespace t4r
