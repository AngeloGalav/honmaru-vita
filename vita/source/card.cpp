#include "card.h"

#include <psp2/io/dirent.h>
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <psp2/rtc.h>

#include <algorithm>

#include "log.h"

namespace t4r {

namespace {
s64 seconds_of(const SceDateTime& t) {
    SceRtcTick now, then;
    SceDateTime first = {};
    first.year = 1970, first.month = 1, first.day = 1;
    if (sceRtcGetTick(&t, &now) < 0 || sceRtcGetTick(&first, &then) < 0)
        return 0;
    return s64(now.tick - then.tick) / s64(sceRtcGetTickResolution());
}
} // namespace

std::shared_ptr<CardFile> CardFile::open(const std::string& path) {
    const int f = sceIoOpen(path.c_str(), SCE_O_RDONLY, 0);
    if (f < 0)
        return nullptr;
    auto c = std::make_shared<CardFile>();
    c->file_ = f;
    c->size_ = u64(std::max<SceOff>(0, sceIoLseek(f, 0, SCE_SEEK_END)));
    return c;
}
CardFile::~CardFile() {
    if (file_ >= 0)
        sceIoClose(file_);
}
bool CardFile::read_at(u64 at, void* to, size_t n) {
    u8* p = static_cast<u8*>(to);
    while (n) {
        const int got = sceIoPread(file_, p, SceSize(std::min<size_t>(n, 1 << 20)), SceOff(at));
        if (got <= 0) {
            say("card: %u bytes at %llu of %llu to %p: %X", unsigned(n), at, size_, static_cast<void*>(p), unsigned(got));
            return false;
        }
        p += got, at += u64(got), n -= size_t(got);
    }
    return true;
}

bool read_file(const std::string& path, Bytes& to) {
    const int f = sceIoOpen(path.c_str(), SCE_O_RDONLY, 0);
    if (f < 0)
        return false;
    const SceOff size = sceIoLseek(f, 0, SCE_SEEK_END);
    sceIoLseek(f, 0, SCE_SEEK_SET);
    to.resize(size_t(std::max<SceOff>(0, size)));
    size_t got = 0;
    while (got < to.size()) {
        const int n = sceIoRead(f, to.data() + got, SceSize(to.size() - got));
        if (n <= 0)
            break;
        got += size_t(n);
    }
    sceIoClose(f);
    return got == to.size();
}

bool write_file(const std::string& path, ByteSpan bytes) {
    const std::string fresh = path + ".new", old = path + ".old";
    const int f = sceIoOpen(fresh.c_str(), SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 0666);
    if (f < 0)
        return false;
    size_t put = 0;
    while (put < bytes.size()) {
        const int n = sceIoWrite(f, bytes.data() + put, SceSize(bytes.size() - put));
        if (n <= 0)
            break;
        put += size_t(n);
    }
    bool ok = put == bytes.size() && sceIoSyncByFd(f, 0) >= 0;
    ok = sceIoClose(f) >= 0 && ok;
    if (!ok) {
        sceIoRemove(fresh.c_str());
        return false;
    }
    // A name can't be given over a file that is there: the old one steps aside until the new one stands.
    sceIoRemove(old.c_str());
    sceIoRename(path.c_str(), old.c_str());
    if (sceIoRename(fresh.c_str(), path.c_str()) < 0) {
        sceIoRename(old.c_str(), path.c_str());
        return false;
    }
    sceIoRemove(old.c_str());
    return true;
}

bool CardSaves::prepare() {
    SceIoStat st;
    return sceIoGetstat(root_.c_str(), &st) >= 0 || sceIoMkdir(root_.c_str(), 0777) >= 0;
}

std::optional<SaveStore::Entry> CardSaves::find(const std::string& path) {
    SceIoStat st;
    if (sceIoGetstat(at(path).c_str(), &st) < 0) {
        // A write cut short between its two names.
        if (path.empty() || sceIoGetstat((at(path) + ".old").c_str(), &st) < 0 || sceIoRename((at(path) + ".old").c_str(), at(path).c_str()) < 0)
            return {};
    }
    return Entry{path.substr(path.rfind('/') + 1), bool(SCE_S_ISDIR(st.st_mode)), u64(st.st_size), seconds_of(st.st_mtime)};
}

std::vector<SaveStore::Entry> CardSaves::list(const std::string& folder) {
    std::vector<Entry> all;
    const int d = sceIoDopen(at(folder).c_str());
    if (d < 0)
        return all;
    for (SceIoDirent e = {}; sceIoDread(d, &e) > 0; e = {}) {
        const std::string name = e.d_name;
        if (name.ends_with(".new") || name.ends_with(".old"))
            continue;
        all.push_back({name, bool(SCE_S_ISDIR(e.d_stat.st_mode)), u64(e.d_stat.st_size), seconds_of(e.d_stat.st_mtime)});
    }
    sceIoDclose(d);
    return all;
}

bool CardSaves::read(const std::string& path, Bytes& to) { return find(path) && read_file(at(path), to); }
bool CardSaves::write(const std::string& path, ByteSpan bytes) { return write_file(at(path), bytes); }
bool CardSaves::make_folder(const std::string& path) { return sceIoMkdir(at(path).c_str(), 0777) >= 0; }
bool CardSaves::remove(const std::string& path) {
    const auto e = find(path);
    return e && (e->folder ? sceIoRmdir(at(path).c_str()) : sceIoRemove(at(path).c_str())) >= 0;
}

} // namespace t4r
