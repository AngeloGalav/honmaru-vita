// What a picture costs the chip: one of them again and again through Screen::draw itself, each time with something left out or changed, and
// by the first so many of its draws. The chip is waited for after each, so the game's own turns and the threads' waits are not in it.
// chip.txt on the card asks for it; a PC's numbers say nothing about the console's.

#include <algorithm>
#include <cstdlib>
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
#include "scene/canvas.h"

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

std::string Screen::sort_of(const Draw& d, const Frame& f) {
    const u32 key = f.targets[d.target].key;
    std::string s = key == 0 ? "" : key == 0x15B ? "arena's screen: " : key >= Canvas::kScreen ? "screen: " : "shadow map: ";
    s += d.small ? "small " : "", s += d.skin ? "fighter" : d.joint ? "joint" : d.mesh ? "mesh" : "flat";
    s += !d.blend ? " solid" : d.src == Draw::kDstAlpha || d.dst == Draw::kDstAlpha || d.dst == Draw::kLessDstAlpha ? " by the mask" : d.dst == Draw::kOne ? " adds" : d.lift ? " lifts" : " over";
    s += d.test != 1 ? " tested" : "", s += d.depth_write ? " depth" : "", s += d.shaded() ? d.env ? " mirror" : d.thrown ? " shadow" : " lit" : "", s += d.fog ? " fog" : "";
    return s;
}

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
    say("cost: everything: %u us, of which %u to give it; the program changed %u times, the scissor %u", whole.all, whole.given, stats.turns, stats.clips);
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
        say("cost: %-34s %6u us (%+d), %u to give it, %u draws", name, it.all, int(it.all - whole.all), it.given, u32(t.draws.size()));
    };
    // Each sort of layer left out by itself.
    std::vector<std::string> sorts;
    for (const Draw& d : f.draws)
        if (const std::string s = sort_of(d, f); std::find(sorts.begin(), sorts.end(), s) == sorts.end())
            sorts.push_back(s);
    for (const std::string& s : sorts)
        part(("- " + s).c_str(), [&](const Draw& d) { return sort_of(d, f) != s; });
    part("nothing", [](const Draw&) { return false; });
    part("without the fighters", [](const Draw& d) { return !d.skin; });
    part("without shadow maps", screens);
    part("without the joints", [](const Draw& d) { return !d.joint; });
    part("without lit and mirrors", [](const Draw& d) { return !d.shaded(); });
    part("without what is no mesh", [](const Draw& d) { return d.mesh; });
    part("without copies and sources", [](const Draw& d) { return !d.copy && d.source == kNoSlot; });
    part("without the small picture's", [](const Draw& d) { return !d.small; });
    part("deep patches small too", {}, [](Draw& d) { d.small |= d.dense; });
    part("the small picture's way alone", {}, [](Draw& d) { if (d.small) d.count = std::min(d.count, 3u); }); // there and back, with next to nothing drawn in it
    part("the small picture's way whole", {}, [](Draw& d) { d.box[0] = d.box[1] = 0, d.box[2] = d.box[3] = 32767; });
    part("the small picture's at full size", {}, [](Draw& d) { d.small = false; });
    part("without what is seen through", [](const Draw& d) { return !d.blend; });
    part("without what is tested", [](const Draw& d) { return d.test == 1; });
    part("nothing tested", {}, [](Draw& d) { d.test = 1; });
    part("nothing seen through", {}, [](Draw& d) { d.blend = d.lift = false; });
    part("neither", {}, [](Draw& d) { d.test = 1, d.blend = d.lift = false; });
    // A surface with soft edges is two draws of the same corners (Recorder::paint): what is solid, which leaves its depth, then the rest.
    const auto of_pair = [&](const Draw& d) { // 1 the first, 2 the second, 0 neither
        const size_t k = size_t(&d - f.draws.data());
        const auto both = [&](size_t i) {
            const Draw &x = f.draws[i], &y = f.draws[i + 1];
            return x.test != 1 && y.test != 1 && x.first == y.first && x.count == y.count && x.mesh == y.mesh && x.target == y.target && x.depth_write && !y.depth_write;
        };
        return k + 1 < f.draws.size() && both(k) ? 1 : k > 0 && both(k - 1) ? 2 : 0;
    };
    std::vector<u8> pair; // of those kept, in their order
    size_t next = 0;
    const auto pairs = [&](const char* name, bool first, bool second, const std::function<void(Draw&, int)>& change = {}) {
        pair.clear(), next = 0;
        for (const Draw& d : f.draws)
            if (const int which = of_pair(d); which == 0 || (which == 1 ? first : second))
                pair.push_back(u8(which));
        part(name, [&](const Draw& d) { const int which = of_pair(d); return which == 0 || (which == 1 ? first : second); }, [&](Draw& d) { if (const int which = pair[next++]; change && which) change(d, which); });
    };
    pairs("without pairs", false, false);
    pairs("pairs: the solid alone", true, false);
    pairs("pairs: one draw, untested", true, false, [](Draw& d, int) { d.test = 1; });
    pairs("pairs: colour, then depth", true, true, [](Draw& d, int which) {
        if (which == 1)
            d.test = 1, d.depth_write = false;
        else
            d.test = 4, d.mask = 0, d.depth_write = true;
    });
    part("without fog", {}, [](Draw& d) { d.fog = false; });
    part("no depth left by layers", {}, [](Draw& d) { d.depth_write &= !d.blend; });
    part("no depth", {}, [](Draw& d) { d.depth = 0, d.depth_write = false; });
    part("no sides left out", {}, [](Draw& d) { d.away = 0; });
    part("unfiltered", {}, [](Draw& d) { d.linear = false; });
    part("a corner of the picture", {}, [&](Draw& d) { if (screens(d)) d.clip[0] = d.clip[1] = 0, d.clip[2] = d.clip[3] = 32; });
    small_shift++;
    part("the small picture at half its size again", {});
    small_shift--;
    sheds = false;
    part("every depth read and kept", {}); // as before 2026-12-30
    sheds = true;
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
    std::fill(std::begin(near_), std::end(near_), Near{});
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

// What is black in one picture alone, and neither in the one before nor in the next: seen on the console, not on a PC. The game's picture
// goes from one buffer to the other, so the one before is still whole when the next tells.
void Screen::flashes(const Frame& f, const std::function<void(const char*, int, int, const u32*)>& keep) {
#ifdef __vita__
    constexpr int kStep = 8;
    struct Seen {
        std::vector<u8> light;
        int w = 0, h = 0, number = 0;
        u16 shown = kNoSlot;
        u32 draws = 0, made = 0, dropped = 0, bytes = 0;
    };
    static Seen seen[3]; // the last is this one
    static int kept = 0, since = 0;
    glFinish();
    const auto pixels = [&](u16 slot, int& across) {
        glBindTexture(GL_TEXTURE_2D, targets_[slot].tex);
        across = (targets_[slot].w + 7) & ~7;
        return static_cast<const u32*>(vglGetTexDataPointer(GL_TEXTURE_2D));
    };
    std::swap(seen[0], seen[1]), std::swap(seen[1], seen[2]);
    Seen& now = seen[2];
    now.w = targets_[f.shown].w, now.h = targets_[f.shown].h, now.number = f.number, now.shown = f.shown;
    now.draws = u32(f.draws.size()), now.made = u32(f.made.size()), now.dropped = u32(f.dropped.size()), now.bytes = 0;
    for (const NewTexture& n : f.made)
        now.bytes += u32(n.tex->w * n.tex->h);
    now.light.clear();
    int across = 0;
    const u32* const px = pixels(f.shown, across);
    if (!px)
        return;
    for (int y = kStep / 2; y < now.h; y += kStep)
        for (int x = kStep / 2; x < now.w; x += kStep) {
            const u32 c = px[y * across + x];
            now.light.push_back(u8(((c & 255) + (c >> 8 & 255) + (c >> 16 & 255)) / 3));
        }
    since++;
    const Seen &a = seen[0], &b = seen[1];
    if (kept >= 8 || since < 30 || a.light.size() != now.light.size() || b.light.size() != now.light.size() || b.shown == now.shown || b.shown == kNoSlot)
        return;
    u32 n = 0, x0 = ~0u, y0 = ~0u, x1 = 0, y1 = 0;
    const u32 wide = u32((now.w - kStep / 2 + kStep - 1) / kStep);
    for (u32 k = 0; k < now.light.size(); k++)
        if (b.light[k] < 10 && a.light[k] > 30 && now.light[k] > 30 && std::abs(int(a.light[k]) - int(now.light[k])) < 20)
            n++, x0 = std::min(x0, k % wide), x1 = std::max(x1, k % wide), y0 = std::min(y0, k / wide), y1 = std::max(y1, k / wide);
    if (n < 12)
        return;
    since = 0;
    int stride = 0;
    std::vector<u32> whole;
    if (const u32* const from = pixels(b.shown, stride)) {
        whole.reserve(size_t(b.w) * size_t(b.h));
        for (int y = 0; y < b.h; y++)
            whole.insert(whole.end(), from + y * stride, from + y * stride + b.w);
        const char name[] = {'f', 'l', 'a', 's', 'h', char('0' + kept++), 0};
        keep(name, b.w, b.h, whole.data());
    }
    say("flash: picture %d of %dx%d: %u places black in it alone, within %u,%u to %u,%u; %u draws, %u textures made (%u texels), %u dropped; before it %u draws, %u made, %u dropped; %u KB of video memory free", b.number, b.w, b.h, n, x0 * kStep, y0 * kStep, x1 * kStep, y1 * kStep,
        b.draws, b.made, b.bytes, b.dropped, a.draws, a.made, a.dropped, unsigned(vglMemFree(VGL_MEM_VRAM) / 1024));
#else
    (void)f, (void)keep;
#endif
}

} // namespace t4r
