#pragma once

// Draws what the recorder wrote down, with OpenGL ES 2: vitaGL on the console, any driver on a PC (tools/view.cpp). All of it on one
// thread, the one that calls open().

#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

#include "render/recorder.h"

namespace t4r {

class Screen {
public:
    static constexpr int kWidth = 960, kHeight = 544;
    // The compiler of the console's programs keeps what it makes in this folder; empty: nowhere.
    bool open(const std::string& programs, std::string& err);
    // Memory of the chip's for `frames` pictures' corners.
    bool room(Frame* frames, int n, u32 corners);
    void draw(const Frame& frame); // into its targets, and then to the screen
    // A picture made elsewhere, over the whole of `shape` (0: the screen's).
    void draw_pixels(const u32* px, int w, int h, float shape, bool cut);
    struct {
        u32 draws = 0, scenes = 0, corners = 0, programs = 0;
        u32 tests = 0; // draws whose program can throw pixels away, which costs the chip its hidden-surface removal
    } stats;
    bool skip_tests = false; // to measure that cost: everything is drawn whole, with holes filled

private:
    struct Target {
        u32 key = 0;
        int w = 0, h = 0;
        unsigned fbo = 0, tex = 0, depth = 0;
        bool fresh = true;
    };
    struct Program {
        unsigned id = 0;
        int size = -1, tint = -1, times = -1, more = -1, fog = -1, alphas = -1, picture = -1;
    };
    struct Texture {
        unsigned id = 0;
        bool linear = false;
        u8 wrap = 0;
    };
    const Program& program(const Draw& d);
    unsigned link(const std::string& vertex, const std::string& fragment, const char* const* names, std::string& err);
    unsigned compile(bool fragment, const std::string& text, std::string& err);
    void make(Target& t, const TargetSize& want);
    void drop(Target& t);
    void targets(const Frame& f);
    void textures(const Frame& f);
    void bind(const Target& t);
    void quad(unsigned tex, bool linear, float x, float y, float w, float h, float u, float v, const float* fade); // in the bound target
    void show(unsigned tex, float shape, bool cut, const float* fade);

    std::string programs_;
    std::unordered_map<u32, Program> made_;
    std::vector<Target> targets_;
    Target copy_;
    std::vector<Texture> textures_;
    std::vector<u32> texels_;
    unsigned corners_ = 0, quad_ = 0, plain_ = 0;
    Program show_;
    int plain_w_ = 0, plain_h_ = 0;
};

} // namespace t4r
