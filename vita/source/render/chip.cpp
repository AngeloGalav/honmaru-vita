// What a picture costs the chip: one of them again and again through Screen::draw itself, each time with something left out or changed, and
// by the first so many of its draws. The chip is waited for after each, so the game's own turns and the threads' waits are not in it.
// chip.txt on the card asks for it; a PC's numbers say nothing about the console's.

#include <algorithm>
#include <functional>

#ifdef __vita__
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/sysmem.h>
#include <vitaGL.h>
#else
#include <GLES2/gl2.h>
#include <chrono>
#endif

#include "render/screen.h"

namespace t4r {
void say(const char* format, ...);
namespace {
u32 now_us() {
#ifdef __vita__
    return sceKernelGetProcessTimeLow();
#else
    return u32(std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());
#endif
}
} // namespace

void Screen::cost(const Frame& f) {
    std::vector<u32> had; // the programs there are: those made for this go again
    for (const auto& [key, p] : made_)
        had.push_back(key);
    Frame t = f;
    t.made.clear(), t.dropped.clear(), t.number = 1;
    struct Time {
        u32 all, given; // until the chip is done; until everything is given to it
    };
    const auto time = [&](int times) {
        draw(t); // its programs are made, its textures where they stay
        glFinish();
        Time sum{};
        for (int k = 0; k < times; k++) {
            const u32 t0 = now_us();
            draw(t);
            const u32 t1 = now_us();
            glFinish();
            sum.all += now_us() - t0, sum.given += t1 - t0;
        }
        return Time{sum.all / u32(times), sum.given / u32(times)};
    };
    // The picture itself is the largest there is; the shadows' maps are not as wide.
    int widest = 0;
    for (const TargetSize& w : f.targets)
        widest = std::max(widest, w.w);
    const auto screens = [&](const Draw& d) { return f.targets[d.target].w * 4 > widest * 3; };

    u32 corners = 0, meshed = 0;
    for (const Draw& d : f.draws)
        (d.mesh ? meshed : corners) += d.count;
    say("cost: %u draws, %u corners of meshes, %u others, %u targets", u32(f.draws.size()), meshed, corners, u32(f.targets.size()));
#ifdef __vita__
    // Where the chip fetches from: the video memory or the processor's.
    const auto where = [](const void* p) {
        SceKernelMemBlockInfo in = {};
        in.size = sizeof in;
        return sceKernelGetMemBlockInfoByAddr(const_cast<void*>(p), &in) >= 0 ? unsigned(in.type) : 0u;
    };
    u32 there = 0, elsewhere = 0;
    std::vector<u16> seen;
    for (const Draw& d : f.draws)
        if (d.texture != kNoSlot && std::find(seen.begin(), seen.end(), d.texture) == seen.end()) {
            seen.push_back(d.texture);
            glBindTexture(GL_TEXTURE_2D, textures_[d.texture].id);
            (where(vglGetTexDataPointer(GL_TEXTURE_2D)) == SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW ? there : elsewhere)++;
        }
    say("cost: %u textures in the video memory, %u elsewhere; the meshes in memory of type %X; %u KB of video memory free", there, elsewhere, where(meshes_ ? meshes_->corners : nullptr), unsigned(vglMemFree(VGL_MEM_VRAM) / 1024));
#endif

    const Time whole = time(6);
    say("cost: everything: %u us, of which %u to give it", whole.all, whole.given);
    using Keep = std::function<bool(const Draw&)>;
    using Change = std::function<void(Draw&)>;
    const auto part = [&](const char* name, const Keep& keep, const Change& change = {}) {
        t.draws.clear();
        for (const Draw& d : f.draws)
            if (!keep || keep(d)) {
                t.draws.push_back(d);
                if (change)
                    change(t.draws.back());
            }
        const Time it = time(4);
        say("cost: %-28s %6u us (%+d), %u to give it, %u draws", name, it.all, int(it.all - whole.all), it.given, u32(t.draws.size()));
    };
    part("nothing", [](const Draw&) { return false; });
    part("without the fighters", [](const Draw& d) { return !d.skin; });
    part("without shadow maps", screens);
    part("without the joints", [](const Draw& d) { return !d.joint; });
    part("without lit and mirrors", [](const Draw& d) { return !d.shaded(); });
    part("without what is no mesh", [](const Draw& d) { return d.mesh; });
    part("without copies and sources", [](const Draw& d) { return !d.copy && d.source == kNoSlot; });
    part("without what is seen through", [](const Draw& d) { return !d.blend; });
    part("without what is tested", [](const Draw& d) { return d.test == 1; });
    part("nothing tested", {}, [](Draw& d) { d.test = 1; });
    part("nothing seen through", {}, [](Draw& d) { d.blend = d.lift = false; });
    part("neither", {}, [](Draw& d) { d.test = 1, d.blend = d.lift = false; });
    part("without fog", {}, [](Draw& d) { d.fog = false; });
    part("no depth left by layers", {}, [](Draw& d) { d.depth_write &= !d.blend; });
    part("no depth", {}, [](Draw& d) { d.depth = 0, d.depth_write = false; });
    part("no sides left out", {}, [](Draw& d) { d.away = 0; });
    part("unfiltered", {}, [](Draw& d) { d.linear = false; });
    part("a corner of the picture", {}, [&](Draw& d) { if (screens(d)) d.clip[0] = d.clip[1] = 0, d.clip[2] = d.clip[3] = 32; });
    one_texture_ = true;
    part("one small texture", {});
    one_texture_ = false;
    // By the first so many, in the game's order: where the time goes on.
    u32 before = 0;
    constexpr u32 kSteps = 20;
    for (u32 k = 1; k <= kSteps; k++) {
        const u32 from = u32(f.draws.size()) * (k - 1) / kSteps, to = u32(f.draws.size()) * k / kSteps;
        t.draws.assign(f.draws.begin(), f.draws.begin() + to);
        const Time it = time(3);
        u32 n = 0, blends = 0, tests = 0, skins = 0, others = 0;
        for (u32 i = from; i < to; i++) {
            const Draw& d = f.draws[i];
            n += d.count, blends += d.blend, tests += d.test != 1, skins += d.skin, others += !d.mesh;
        }
        say("cost: up to draw %4u: %6u us (%+d): %u corners, %u blended, %u tested, %u of fighters, %u no meshes, the last on %dx%d", to, it.all, int(it.all - before), n, blends, tests, skins, others, to ? f.targets[f.draws[to - 1].target].w : 0,
            to ? f.targets[f.draws[to - 1].target].h : 0);
        before = it.all;
    }
    for (auto at = made_.begin(); at != made_.end();)
        if (std::find(had.begin(), had.end(), at->first) == had.end()) {
            if (at->second.id)
                glDeleteProgram(at->second.id);
            at = made_.erase(at);
        } else {
            ++at;
        }
    t.draws = f.draws;
    draw(t); // as it was
    glFinish();
    say("cost: done");
}

} // namespace t4r
