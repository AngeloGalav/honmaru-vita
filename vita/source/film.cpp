#include "film.h"

#include <arm_neon.h>
#include <malloc.h>
#include <psp2/avplayer.h>
#include <psp2/gxm.h>
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/sysmem.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/sysmodule.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <new>

#include "log.h"

namespace t4r {

namespace {
constexpr int kRate = 44100;

// What the player keeps for itself comes from the heap; its pictures from video memory the chip can write (console.cpp leaves some).
void* take(void*, uint32_t align, uint32_t size) { return memalign(std::max<uint32_t>(align, 16), size); }
void give(void*, void* p) { std::free(p); }
void* take_picture_memory(void*, uint32_t, uint32_t size) {
    const SceSize whole = (size + 0x3FFFF) & ~0x3FFFFu;
    const SceUID block = sceKernelAllocMemBlock("film", SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW, whole, nullptr);
    void* at = nullptr;
    if (block < 0 || sceKernelGetMemBlockBase(block, &at) < 0 || sceGxmMapMemory(at, whole, SceGxmMemoryAttribFlags(SCE_GXM_MEMORY_ATTRIB_READ | SCE_GXM_MEMORY_ATTRIB_WRITE)) < 0) {
        say("film: no %u KB of video memory (%X)", unsigned(whole) / 1024, unsigned(block));
        if (block >= 0)
            sceKernelFreeMemBlock(block);
        return nullptr;
    }
    return at;
}
void give_picture_memory(void*, void* p) {
    if (const SceUID block = p ? sceKernelFindMemBlockByAddr(p, 0) : -1; block >= 0) {
        sceGxmUnmapMemory(p);
        sceKernelFreeMemBlock(block);
    }
}

struct OpenFile {
    int file = -1;
};
int file_open(void* self, const char* name) {
    auto* f = static_cast<OpenFile*>(self);
    f->file = sceIoOpen(name, SCE_O_RDONLY, 0);
    return f->file < 0 ? f->file : 0;
}
int file_close(void* self) {
    auto* f = static_cast<OpenFile*>(self);
    if (f->file >= 0)
        sceIoClose(f->file);
    f->file = -1;
    return 0;
}
int file_read(void* self, uint8_t* to, uint64_t at, uint32_t n) { return sceIoPread(static_cast<OpenFile*>(self)->file, to, n, SceOff(at)); }
uint64_t file_size(void* self) {
    SceIoStat st = {};
    return sceIoGetstatByFd(static_cast<OpenFile*>(self)->file, &st) < 0 ? 0 : uint64_t(st.st_size);
}

// A line of luma and its line of chroma to 0xAABBGGRR, BT.601 as MPEG-2 has it at this size.
void convert(const u8* luma, const u8* chroma, u32* to, int n) {
    const uint8x8_t k16 = vdup_n_u8(16), k128 = vdup_n_u8(128);
    int x = 0;
    for (; x + 16 <= n; x += 16) {
        const uint8x16_t y = vld1q_u8(luma + x);
        const uint8x8x2_t c = vld2_u8(chroma + x);
        const int16x8_t u = vreinterpretq_s16_u16(vsubl_u8(c.val[0], k128)), v = vreinterpretq_s16_u16(vsubl_u8(c.val[1], k128));
        // 1.164, 1.596, 0.391, 0.813, 2.018 in 1/64
        const int16x8_t r = vmulq_n_s16(v, 102), g = vaddq_s16(vmulq_n_s16(u, 25), vmulq_n_s16(v, 52)), b = vmulq_n_s16(u, 129);
        const int16x8x2_t rr = vzipq_s16(r, r), gg = vzipq_s16(g, g), bb = vzipq_s16(b, b);
        for (int half = 0; half < 2; half++) {
            const uint8x8_t part = half ? vget_high_u8(y) : vget_low_u8(y);
            const int16x8_t l = vmulq_n_s16(vreinterpretq_s16_u16(vmovl_u8(vqsub_u8(part, k16))), 74);
            uint8x8x4_t p;
            p.val[0] = vqrshrun_n_s16(vqaddq_s16(l, rr.val[half]), 6);
            p.val[1] = vqrshrun_n_s16(vqsubq_s16(l, gg.val[half]), 6);
            p.val[2] = vqrshrun_n_s16(vqaddq_s16(l, bb.val[half]), 6);
            p.val[3] = vdup_n_u8(255);
            vst4_u8(reinterpret_cast<u8*>(to + x + 8 * half), p);
        }
    }
    for (; x < n; x++)
        to[x] = 0xFF000000;
}
} // namespace

struct CardFilm::Player {
    OpenFile file;
    SceAvPlayerHandle at = 0;
    ~Player() {
        if (at) {
            sceAvPlayerStop(at);
            sceAvPlayerClose(at);
        }
        file_close(&file);
    }
};

CardFilm::CardFilm(std::string folder, SoundOut& sound) : folder_(std::move(folder)), sound_(sound) {}
CardFilm::~CardFilm() {
    quit_ = true;
    thread_.join();
    sound_.film_stop();
}

bool CardFilm::open(const Disc&, int film, std::string& err) {
    char name[16];
    std::snprintf(name, sizeof name, "/%02d.mp4", film);
    const std::string path = folder_ + name;
    if (const int f = sceIoOpen(path.c_str(), SCE_O_RDONLY, 0); f < 0)
        return err = path + " is not on the card", false;
    else
        sceIoClose(f);
    static const int module = sceSysmoduleLoadModule(SCE_SYSMODULE_AVPLAYER);
    if (module < 0)
        return err = "the console's player does not load", false;
    player_ = std::make_unique<Player>();
    SceAvPlayerInitData with = {};
    with.memoryReplacement = {nullptr, take, give, take_picture_memory, give_picture_memory};
    with.fileReplacement = {&player_->file, file_open, file_close, file_read, file_size};
    with.basePriority = 0xA0;
    with.numOutputVideoFrameBuffers = 5;
    with.autoStart = SCE_TRUE; // sceAvPlayerStart is refused until the file has been looked at
    const SceAvPlayerHandle h = sceAvPlayerInit(&with);
    // The handle is an address, which can look negative: only the player's own errors are errors.
    if (h == 0 || (u32(h) & 0xFFFF0000) == 0x806A0000)
        return player_.reset(), err = "the console's player does not begin", false;
    player_->at = h;
    if (const int r = sceAvPlayerAddSource(h, path.c_str()); r < 0)
        return player_.reset(), err = "the console's player refuses " + path, false;
    // The first picture takes about a second, in which the player says that it isn't active.
    const u32 t0 = sceKernelGetProcessTimeLow();
    if (!thread_.start("honmaru film", 90, 2, 128 << 10, [this] { work(); }))
        return player_.reset(), err = "no thread for the film", false;
    for (;;) {
        {
            std::lock_guard l(lock_);
            if (fresh_)
                break;
        }
        if (sceKernelGetProcessTimeLow() - t0 > 6000000) {
            quit_ = true;
            thread_.join();
            return player_.reset(), err = "no picture of " + path + " came", false;
        }
        sceKernelDelayThread(2000);
    }
    say("film %d: %d by %d, the first picture after %u ms", film, ready_.width, ready_.height, unsigned(sceKernelGetProcessTimeLow() - t0) / 1000);
    return true;
}

void CardFilm::work() {
    last_us_ = sceKernelGetProcessTimeLow();
    while (!quit_) {
        take_sound();
        const bool any = take_picture();
        if (starved_)
            break;
        // The end: the player says so, or nothing has come for three seconds.
        if (!any && pictures_ && (!sceAvPlayerIsActive(player_->at) || sceKernelGetProcessTimeLow() - last_us_ > 3000000))
            break;
        sceKernelDelayThread(2000);
    }
    say("film: %s after %u pictures, %u passed over, %u us to make one; the sound ran out %u times", quit_ ? "left" : "over", pictures_, late_, making_us_ / std::max(1u, pictures_), gaps_);
    over_ = true;
}

bool CardFilm::take_picture() {
    SceAvPlayerFrameInfo now = {}, info = {};
    bool any = false;
    for (int k = 0; k < 4 && sceAvPlayerGetVideoData(player_->at, &now); k++)
        info = now, any = true;
    if (!any || !info.pData)
        return false;
    const int width = int(info.details.video.width), height = int(info.details.video.height);
    if (width <= 0 || height <= 0 || width > 1280 || height > 720)
        return false;
    const u32 t0 = sceKernelGetProcessTimeLow();
    const size_t w = size_t(width), pitch = (w + 15) & ~size_t(15), rows = (size_t(height) + 15) & ~size_t(15);
    try {
        made_.resize(w * size_t(height));
    } catch (const std::bad_alloc&) { // the film ends; the game goes on
        const struct mallinfo m = mallinfo();
        say("film: no memory for a picture: %u KB of the heap in use, %u KB free in it", unsigned(m.uordblks) / 1024, unsigned(m.fordblks) / 1024);
        starved_ = true;
        return false;
    }
    // Video memory is slow to read by pieces: a line at a time into the cache.
    alignas(16) static u8 luma[2][1280], chroma[1280];
    for (int y = 0; y < height; y += 2) {
        std::memcpy(luma[0], info.pData + size_t(y) * pitch, pitch), std::memcpy(luma[1], info.pData + size_t(y + 1) * pitch, pitch);
        std::memcpy(chroma, info.pData + pitch * rows + size_t(y / 2) * pitch, pitch);
        for (int k = 0; k < 2 && y + k < height; k++)
            convert(luma[k], chroma, &made_[size_t(y + k) * w], width);
    }
    const int number = int((info.timeStamp * 30000 + 500500) / 1001000); // from thousandths of a second
    if (last_ >= 0 && number > last_ + 1)
        late_ += u32(number - last_ - 1);
    last_ = number;
    pictures_++, last_us_ = sceKernelGetProcessTimeLow(), making_us_ += last_us_ - t0;
    std::lock_guard l(lock_);
    ready_.rgba.swap(made_), ready_.width = width, ready_.height = height;
    ready_at_ = number, fresh_ = true;
    return true;
}

// Some 60 ms of it wait for the speakers, no more: the player shows its pictures by the sound that is taken from it (inferred).
void CardFilm::take_sound() {
    SceAvPlayerFrameInfo info = {};
    const bool playing = playing_;
    if (playing && !early_.empty()) {
        sound_.film(early_.data(), early_.size() / 2, early_rate_);
        early_.clear(), sounding_ = true;
    }
    const auto left = [&] { return playing ? sound_.film_waiting() : early_.size() / 2; };
    size_t waiting = left();
    if (playing && sounding_ && waiting == 0)
        gaps_++, sounding_ = false;
    while (waiting < 48000 * 60 / 1000 && sceAvPlayerGetAudioData(player_->at, &info)) {
        const s16* from = reinterpret_cast<const s16*>(info.pData);
        const size_t n = info.details.audio.size / 2, channels = info.details.audio.channelCount;
        if (!from || !n || !channels)
            break;
        const int rate = info.details.audio.sampleRate ? int(info.details.audio.sampleRate) : kRate;
        std::vector<s16> both;
        if (channels == 1) {
            both.reserve(2 * n);
            for (size_t i = 0; i < n; i++)
                both.insert(both.end(), 2, from[i]);
        }
        const s16* const pcm = channels == 1 ? both.data() : from;
        const size_t frames = channels == 1 ? n : n / 2;
        if (playing)
            sound_.film(pcm, frames, rate), sounding_ = true;
        else
            early_.insert(early_.end(), pcm, pcm + 2 * frames), early_rate_ = rate;
        waiting = left();
    }
}

bool CardFilm::next(Picture& out) {
    playing_ = true;
    std::lock_guard l(lock_);
    if (fresh_) {
        out.width = ready_.width, out.height = ready_.height;
        out.rgba.swap(ready_.rgba);
        shown_ = ready_at_, fresh_ = false;
        return true;
    }
    return !over_;
}

} // namespace t4r
