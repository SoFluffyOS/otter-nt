// An image that comes in pieces while it is used, as from a server: a directory with a file for each piece, named by its number, and
// the file "image" with the size of the whole image and that of a piece. Whoever fills it hears on the standard output which pieces
// are wanted, and tells on the standard input which have come. They have to be right already: nothing here checks them.
//
//   pieces N 4-17 20-31   what is left to read, in order; N pieces it would have been without what is there already
//   need 5                it waits for this one now
//   used 5                this one was deleted, as nothing needs it any more
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <set>
#include <thread>

#include "image.hpp"

namespace setup {
namespace {

struct Arrivals {  // outlives main(): its thread may still wait for a line then
    std::mutex mu;
    std::condition_variable cv;
    std::set<u64> here, asked;
    bool over = false;

    void listen() {
        char line[64];
        while (std::fgets(line, sizeof line, stdin)) {
            std::lock_guard lk(mu);
            here.insert(std::strtoull(line, nullptr, 10));
            cv.notify_all();
        }
        std::lock_guard lk(mu);
        over = true;
        cv.notify_all();
    }
};

class Pieces : public Source {
public:
    explicit Pieces(std::string dir) : dir_(std::move(dir)) {
        unsigned long long all = 0, one = 0;
        FILE* f = std::fopen((dir_ + "/image").c_str(), "r");
        const bool ok = f && std::fscanf(f, "%llu %llu", &all, &one) == 2 && one >= 1 && one <= (1u << 30);
        if (f) std::fclose(f);
        if (!ok) fail("The directory does not say which image its pieces are of.");
        size_ = all;
        piece_ = one;
        std::thread([a = arrivals_] { a->listen(); }).detach();
    }

    void read(u64 at, void* to, size_t n) const override {
        if (at > size_ || n > size_ - at) fail("The image is not complete.");
        for (auto* out = static_cast<u8*>(to); n;) {
            const u64 k = at / piece_, from = at % piece_;
            const size_t some = static_cast<size_t>(std::min<u64>(n, piece_ - from));
            const int fd = wait_for(k);
            size_t done = 0;
            while (done < some) {
                const ssize_t got = pread(fd, out + done, some - done, static_cast<off_t>(from + done));
                if (got < 0 && errno == EINTR) continue;
                if (got <= 0) break;
                done += static_cast<size_t>(got);
            }
            close(fd);
            if (done < some) fail("Piece %llu of the image cannot be read.", static_cast<unsigned long long>(k));
            out += some, at += some, n -= some;
        }
    }

    void expect(const std::vector<Extent>& parts, const std::vector<Extent>& all) override {
        std::set<u64> whole;
        for (const Extent& e : all) each(e, [&](u64 k) { whole.insert(k); });
        std::string line = "pieces " + std::to_string(whole.size());
        std::lock_guard lk(mu_);
        for (const Extent& e : parts) each(e, [&](u64 k) { ++users_[k]; });
        for (auto i = users_.begin(); i != users_.end();) {
            const u64 a = i->first;
            u64 b = a;
            while (++i != users_.end() && i->first == b + 1) ++b;
            line += " " + std::to_string(a) + "-" + std::to_string(b);
        }
        std::printf("%s\n", line.c_str());
        std::fflush(stdout);
    }

    void done_with(const Extent& part) override {
        each(part, [&](u64 k) {
            {
                std::lock_guard lk(mu_);
                auto i = users_.find(k);
                if (i == users_.end() || --i->second) return;
                users_.erase(i);
            }
            {
                std::lock_guard lk(arrivals_->mu);
                unlink(name(k).c_str());
                arrivals_->here.erase(k);
                arrivals_->asked.erase(k);
            }
            std::printf("used %llu\n", static_cast<unsigned long long>(k));
            std::fflush(stdout);
        });
    }

private:
    std::string name(u64 k) const { return dir_ + "/" + std::to_string(k); }

    template <class F>
    void each(const Extent& e, F f) const {
        if (e.size)
            for (u64 k = e.at / piece_; k <= (e.at + e.size - 1) / piece_; ++k) f(k);
    }

    int wait_for(u64 k) const {
        for (;;) {
            const int fd = open(name(k).c_str(), O_RDONLY | O_CLOEXEC);
            if (fd >= 0) return fd;
            if (errno != ENOENT) fail("Piece %llu of the image cannot be read: %s.", static_cast<unsigned long long>(k), std::strerror(errno));
            Arrivals& a = *arrivals_;
            std::unique_lock lk(a.mu);
            a.here.erase(k);
            if (access(name(k).c_str(), F_OK) == 0) continue;  // it came just now
            if (a.asked.insert(k).second) {
                std::printf("need %llu\n", static_cast<unsigned long long>(k));
                std::fflush(stdout);
            }
            a.cv.wait(lk, [&] { return a.over || a.here.count(k); });
            if (!a.here.count(k)) fail("The rest of the image did not come.");
            a.asked.erase(k);
        }
    }

    std::string dir_;
    u64 piece_ = 0;
    std::shared_ptr<Arrivals> arrivals_ = std::make_shared<Arrivals>();
    std::mutex mu_;
    std::map<u64, int> users_;
};

}  // namespace

std::unique_ptr<Source> open_pieces(const std::string& dir) { return std::make_unique<Pieces>(dir); }

}  // namespace setup
