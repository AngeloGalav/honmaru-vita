#pragma once
// A picture's draws given to the chip by libGXM itself. vitaGL looks everything up again for each draw: the program for its blend, the corners'
// layout, the texture. Here all of that is found once a program.
#include <psp2/gxm.h>

#include <memory>
#include <string>
#include <vector>

#include "recorder.h"

namespace t4r {

class Quick {
public:
    struct Program {
        std::vector<u32> code[2]; // of the corners, of the pixels: the chip's patcher reads them for as long as they are used
        SceGxmShaderPatcherId id[2] = {};
        const SceGxmProgram* text(int which) const { return reinterpret_cast<const SceGxmProgram*>(code[which].data()); }
        SceGxmVertexProgram *corners = nullptr, *still = nullptr; // still: for the tests, every corner is the first: as many of them, none fetched
        std::vector<std::pair<u32, SceGxmFragmentProgram*>> pixels; // by blend and mask
        enum VertexNumber { kSize, kTint, kRow0, kRow1, kRow2, kRow3, kLit, kMap, kWorld, kView, kLamps, kLights, kJoint, kBone, kLight, kHue, kAmbient, kTowards, kPower, kVertexNumbers };
        enum PixelNumber { kTimes, kMore, kFog, kAlphas, kPixelNumbers };
        struct Number { // where it lies among the program's own, and how much of it there is: in floats
            u32 at = 0, room = 0;
        };
        Number number[kVertexNumbers], pixel_number[kPixelNumbers];
        // All of a program's numbers as they are now, to go to the chip's memory in one piece: libGXM's own call for each took longer than all else.
        std::vector<float> now[2];
        int unit = -1; // the texture's
        std::vector<u32> streams; // where in a corner each begins
        u32 step = 32;
        float tint[4] = {1, 1, 1, 1};
        bool tried = false, works = false;
    };
    // The next draws are other than what the chip was told last.
    void lost() { was_ = nullptr, on_ = nullptr; }
    // Where the time goes, for the tests: what came before draw(), the programs, the streams and the texture, the numbers, the tiles, the draw.
    enum Part { kBefore, kPrograms, kSources, kNumbers, kTiles, kGiven, kParts };
    static inline bool testing = false; // `still` is made too
    bool timed = false, still = false, tiles = true; // tiles: what lies within its clip is given its tiles
    u32 part_us[kParts] = {};
    u32 since = 0;
    void part(Part k) {
        if (timed) {
            const u32 now = clock();
            part_us[k] += now - since, since = now;
        }
    }
    static u32 clock();
    void end();
    // False: vitaGL has to do it. `texture`: vitaGL's; `corners`: where its first corner lies.
    bool draw(const Frame& f, const Draw& d, Program& p, const char* const* names, const TargetSize& on, unsigned texture, const void* corners);

private:
    bool make(Program& p, const Draw& d, const char* const* names);
    SceGxmFragmentProgram* pixels(Program& p, const Draw& d);
    const Draw* was_ = nullptr;
    const Program* on_ = nullptr;
    const void* from_ = nullptr;
    const SceGxmFragmentProgram* put_ = nullptr;
    unsigned texture_ = 0;
    u32 words_[4] = {}; // the texture's, as the chip has them
    bool tiled_ = false;
};

} // namespace t4r
