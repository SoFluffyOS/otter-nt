// Reads Windows images: .wim and .esd files, and the ISO files that have one inside.
#pragma once
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "codec.hpp"

namespace setup {

struct Error {
    std::string text;
};
[[noreturn]] void fail(const char* format, ...) __attribute__((format(printf, 1, 2)));

// A part of a file, or several one after another.
class Source {
public:
    struct Extent {
        u64 at, size;
    };
    explicit Source(int fd);  // the whole file
    Source(int fd, std::vector<Extent> parts);
    virtual ~Source() = default;
    virtual void read(u64 at, void* to, size_t n) const;
    u64 size() const { return size_; }

    // Which parts will be read next, about in this order, and which it would have been if nothing were there yet. After each, done_with().
    virtual void expect(const std::vector<Extent>& parts, const std::vector<Extent>& all) { (void)parts, (void)all; }
    virtual void done_with(const Extent& part) { (void)part; }

protected:
    Source() = default;
    u64 size_ = 0;

private:
    int fd_ = -1;
    std::vector<Extent> parts_;
};

// An image that comes in pieces while it is used (pieces.cpp).
std::unique_ptr<Source> open_pieces(const std::string& dir);

// The file sources/install.wim or .esd of an ISO file; nothing if it is not one.
bool open_iso(int fd, std::unique_ptr<Source>& found);

struct Node {  // a file or directory
    std::string name;  // UTF-8
    u32 attributes = 0;
    u64 written = 0;  // 100 ns since 1601
    Sha1 hash{};
    std::vector<std::unique_ptr<Node>> children;
    bool directory() const { return attributes & 0x10; }
    const Node* child(const std::string& name) const;  // whatever its case
};

class Wim {
public:
    explicit Wim(std::unique_ptr<Source> file);

    struct Edition {
        int index;
        std::string id, name, language;
        int architecture = -1, build = 0;  // 12: ARM64, 9: x64
        std::string kind;                  // Client, Server, WindowsPE
    };
    const std::vector<Edition>& editions() const { return editions_; }
    std::unique_ptr<Node> tree(int index) const;

    // Which bytes make up a file.
    u64 size_of(const Sha1& hash) const;

    // One file's way out: gets all of its bytes, in pieces of any order that do not overlap.
    struct Wanted {
        Sha1 hash;
        std::function<void(u64 at, const u8* data, size_t n)> write;
    };
    // Unpacks them with several threads; write() is called from any of them. progress(n) gets the bytes done since
    // the last call and returns whether to go on. packed(n), before the first, says how much of the image it takes.
    // `all` are the hashes of what would have been wanted if nothing were there yet, if that is not the same.
    void extract(std::vector<Wanted> wanted, int threads, const std::function<bool(u64)>& progress,
                 const std::function<void(u64)>& packed = {}, const std::vector<Sha1>& all = {}) const;

private:
    enum Format { None, Xpress, Lzx, Lzms };
    struct Resource {
        u64 at = 0, packed = 0, size = 0;
        u8 flags = 0;
    };
    struct Solid {  // many files packed as one
        u64 at, size;                // unpacked: where it begins in its run of solid resources
        u32 chunk;
        Format format;
        std::vector<u64> chunks;     // where each is in the file, and the end
    };
    struct Blob {
        Resource r;
        int run = -1;  // for r.at: which run of solid resources
    };
    struct HashOf {
        size_t operator()(const Sha1& h) const { return static_cast<size_t>(le64(h.b)); }
    };
    struct Piece {
        u64 at;  // in the chunk's unpacked bytes
        u64 file_at;
        size_t n;
        const Wanted* w;
    };
    struct Job {
        const Solid* solid = nullptr;
        size_t chunk = 0;
        std::vector<Piece> pieces;
        const Wanted* alone = nullptr;  // a resource of its own
        const Resource* r = nullptr;
        Source::Extent part() const {
            return alone ? Source::Extent{r->at, r->packed} : Source::Extent{solid->chunks[chunk], solid->chunks[chunk + 1] - solid->chunks[chunk]};
        }
    };
    std::vector<Job> jobs_for(const std::vector<Wanted>& wanted) const;
    static Resource resource(const u8* p);
    static bool unpack(Format f, const u8* in, size_t in_size, u8* out, size_t out_size);
    std::vector<u8> read_all(const Resource& r) const;
    void read_resource(const Resource& r, const std::function<bool(u64, const u8*, size_t)>& to) const;
    void read_table(const Resource& r);
    void read_xml(const Resource& r);
    std::unique_ptr<Node> read_node(const std::vector<u8>& d, u64& at, u64& below, bool& end) const;
    void read_children(const std::vector<u8>& d, u64 at, Node& of, int depth) const;

    std::unique_ptr<Source> file_;
    Format format_ = None;
    u32 chunk_ = 0;
    std::vector<Edition> editions_;
    std::vector<Resource> metadata_;
    std::vector<std::vector<Solid>> runs_;
    std::unordered_map<Sha1, Blob, HashOf> blobs_;
};

std::string utf8(const u8* p, size_t units);  // from UTF-16
bool same_name(const std::string& a, const std::string& b);

}  // namespace setup
