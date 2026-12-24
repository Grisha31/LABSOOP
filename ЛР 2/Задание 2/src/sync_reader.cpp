#include "core.hpp"
#include <stdexcept>

namespace lm {
class SyncReader final : public Reader {
    const Paths& paths_;
    const std::size_t size_;
    Trace& trace_;
    struct File {
        std::ifstream stream;
        std::uint64_t offset = 0;
        bool eof = false;
        explicit File(const fs::path& path) : stream(path, std::ios::binary) {}
    };
    std::vector<File> files_;
public:
    SyncReader(const Paths& paths, std::size_t size, Trace& trace)
        : paths_(paths), size_(size), trace_(trace) {
        for (const auto& p : paths) {
            files_.emplace_back(p);
            if (!files_.back().stream) throw std::runtime_error("cannot open input: " + utf8(p));
        }
    }
    void prime(std::size_t) override {}
    void pull(std::size_t i, std::string& block) override {
        auto& file = files_[i];
        if (file.eof) { block.clear(); return; }
        block.resize(size_);
        auto& f = file.stream;
        trace_.begin_read();
        f.read(block.data(), static_cast<std::streamsize>(size_));
        auto n = static_cast<std::size_t>(f.gcount());
        bool failed = f.bad() || (f.fail() && !f.eof());
        trace_.completion(i, file.offset, n, failed ? 1 : 0, f.eof());
        if (failed) throw std::runtime_error("read failed: " + utf8(paths_[i]));
        file.offset += n;
        file.eof = f.eof();
        block.resize(n);
    }
};
std::unique_ptr<Reader> open_sync(const Paths& p, std::size_t n, Trace& t) {
    return std::make_unique<SyncReader>(p, n, t);
}
}