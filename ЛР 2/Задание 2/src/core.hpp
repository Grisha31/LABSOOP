#pragma once
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace lm {
namespace fs = std::filesystem;
using Paths = std::vector<fs::path>;
using Clock = std::chrono::steady_clock;

std::string utf8(const fs::path& path);

struct Event {
    std::int64_t timestamp;
    std::string line;
};
Event parse(std::string line);

class Reader {
public:
    virtual ~Reader() = default;
    virtual void prime(std::size_t source) = 0;
    virtual void pull(std::size_t source, std::string& block) = 0;
};

class Trace {
public:
    Trace(const fs::path& path, Clock::time_point start);
    void begin_read();
    std::size_t peak_pending() const { return peak_; }
    void completion(std::size_t file, std::uint64_t offset, std::size_t bytes,
                    int error, bool eof);
    void close();
private:
    std::vector<char> buffer_;
    std::ofstream out_;
    Clock::time_point start_;
    std::uint64_t sequence_ = 0;
    std::size_t pending_ = 0, peak_ = 0;
};

std::unique_ptr<Reader> open_sync(const Paths&, std::size_t block_size, Trace&);
std::unique_ptr<Reader> open_async(const Paths&, std::size_t block_size,
                                   std::size_t max_ops, Trace&);

class Cursor {
public:
    std::optional<Event> next(Reader&, std::size_t file, const fs::path& path);
private:
    std::string block_;
    std::size_t position_ = 0;
    std::uint64_t line_number_ = 0;
    bool ended_ = false;
    std::optional<std::int64_t> previous_;
};

std::uint64_t merge(Reader&, const Paths&, std::ostream&);
}