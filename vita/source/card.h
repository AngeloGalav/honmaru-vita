#pragma once

// The memory card's files: the game's data, and its saves.

#include <memory>
#include <string>

#include "platform/platform.h"

namespace t4r {

class CardFile final : public ByteSource {
public:
    static std::shared_ptr<CardFile> open(const std::string& path);
    ~CardFile() override;
    u64 size() const override { return size_; }
    bool read_at(u64 at, void* to, size_t n) override; // from any thread

private:
    int file_ = -1;
    u64 size_ = 0;
};

class CardSaves final : public SaveStore {
public:
    explicit CardSaves(std::string root) : root_(std::move(root)) {}
    bool prepare() override;
    std::optional<Entry> find(const std::string& path) override;
    std::vector<Entry> list(const std::string& folder) override;
    bool read(const std::string& path, Bytes& to) override;
    bool write(const std::string& path, ByteSpan bytes) override;
    bool make_folder(const std::string& path) override;
    bool remove(const std::string& path) override;

private:
    std::string at(const std::string& path) const { return path.empty() ? root_ : root_ + "/" + path; }
    std::string root_;
};

bool read_file(const std::string& path, Bytes& to);
bool write_file(const std::string& path, ByteSpan bytes); // whole, or the old one stays

} // namespace t4r
