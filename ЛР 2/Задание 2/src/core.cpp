#include "core.hpp"
#include <charconv>
#include <stdexcept>
#include <string_view>

namespace lm {
std::string utf8(const fs::path& p) {
    auto u = p.u8string();
    return {u.begin(), u.end()};
}

Event parse(std::string line) {
    const auto sep = line.find_first_of(" \t");
    if (sep == std::string::npos || sep == 0)
        throw std::invalid_argument("expected an integer, a space or tab, and a message");
    std::string_view token(line.data(), sep);
    if (token.front() == '+') {
        token.remove_prefix(1);
        if (token.empty() || token.front() < '0' || token.front() > '9')
            throw std::invalid_argument("invalid timestamp");
    }
    std::int64_t stamp{};
    const auto end = token.data() + token.size();
    const auto result = std::from_chars(token.data(), end, stamp);
    if (result.ec != std::errc{} || result.ptr != end)
        throw std::invalid_argument("invalid timestamp or timestamp out of int64 range");
    return {stamp, std::move(line)};
}

std::optional<Event> Cursor::next(Reader& reader, std::size_t file, const fs::path& path) {
    if (ended_) return {};
    std::string line;
    bool has_newline = false;
    for (;;) {
        if (position_ == block_.size()) {
            reader.pull(file, block_);
            position_ = 0;
            if (block_.empty()) {
                ended_ = true;
                if (line.empty()) return {};
                break;
            }
        }
        const auto newline = block_.find('\n', position_);
        const auto end = newline == std::string::npos ? block_.size() : newline;
        line.append(block_, position_, end - position_);
        position_ = end;
        if (newline != std::string::npos) {
            ++position_;
            has_newline = true;
            break;
        }
    }
    if (has_newline && !line.empty() && line.back() == '\r') line.pop_back();
    if (line_number_ == 0 && line.starts_with("\xEF\xBB\xBF")) {
        line.erase(0, 3);
        if (ended_ && line.empty()) return {};
    }
    ++line_number_;
    try {
        Event e = parse(std::move(line));
        if (previous_ && e.timestamp < *previous_)
            throw std::invalid_argument("timestamps decrease");
        previous_ = e.timestamp;
        return e;
    } catch (const std::invalid_argument& err) {
        throw std::runtime_error(utf8(path) + ":" + std::to_string(line_number_) + ": " + err.what());
    }
}

std::uint64_t merge(Reader& reader, const Paths& paths, std::ostream& out) {
    std::vector<Cursor> cursors(paths.size());
    std::vector<std::optional<Event>> heads(paths.size());
    for (std::size_t i = 0; i < paths.size(); ++i) reader.prime(i);
    for (std::size_t i = 0; i < paths.size(); ++i)
        heads[i] = cursors[i].next(reader, i, paths[i]);

    std::uint64_t count = 0;
    for (;;) {
        std::size_t first = paths.size();
        for (std::size_t i = 0; i < heads.size(); ++i) {
            if (!heads[i]) continue;
            if (first == paths.size() || heads[i]->timestamp < heads[first]->timestamp)
                first = i;
        }
        if (first == paths.size()) break;
        out << heads[first]->line << '\n';
        if (!out) throw std::runtime_error("cannot write merged output");
        ++count;
        heads[first] = cursors[first].next(reader, first, paths[first]);
    }
    return count;
}

Trace::Trace(const fs::path& path, Clock::time_point start)
    : buffer_(65536), start_(start) {
    out_.rdbuf()->pubsetbuf(buffer_.data(), static_cast<std::streamsize>(buffer_.size()));
    out_.exceptions(std::ios::badbit | std::ios::failbit);
    out_.open(path, std::ios::binary);
    out_ << "seq\telapsed_us\tfile_no\toffset\tbytes\tstatus\terror_code\n";
}
void Trace::begin_read() {
    ++pending_;
    if (pending_ > peak_) peak_ = pending_;
}
void Trace::completion(std::size_t file, std::uint64_t offset, std::size_t bytes,
                       int error, bool eof) {
    --pending_;
    const auto us = std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-start_).count();
    out_ << ++sequence_ << '\t' << us << '\t' << file+1 << '\t' << offset
         << '\t' << bytes << '\t' << (error ? "ERROR" : eof ? "EOF" : "OK")
         << '\t' << error << '\n';
}
void Trace::close() { out_.close(); }
} 