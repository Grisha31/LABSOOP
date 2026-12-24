#include "core.hpp"
#include <charconv>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace {
using namespace lm;
std::size_t positive(const wchar_t* arg, const char* label) {
    auto s = utf8(fs::path(arg));
    std::size_t n{};
    auto [end, ec] = std::from_chars(s.data(), s.data() + s.size(), n);
    if (ec != std::errc{} || end != s.data() + s.size() || n == 0)
        throw std::invalid_argument(std::string(label) + " must be a positive integer");
    return n;
}
void wall_time(const char* label) {
    auto t = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
    std::tm local{};
    localtime_s(&local, &t);
    std::cout << label << std::put_time(&local, "%Y-%m-%d %H:%M:%S") << '\n';
}

class StagedOutput {
    fs::path dir_, part_;
public:
    explicit StagedOutput(const fs::path& target): dir_(target.wstring() + L".work"), part_(dir_ / L"merged.tmp") {
        if (!fs::create_directory(dir_))
            throw std::runtime_error("work directory already exists: " + utf8(dir_));
    }
    ~StagedOutput() {
        std::error_code ignored;
        fs::remove(part_, ignored);
        fs::remove(dir_, ignored);
    }
    const fs::path& file() const { return part_; }
    void publish(const fs::path& target) { fs::rename(part_, target); }
};

void run(int argc, wchar_t** argv, Clock::time_point start) {
    if (argc < 6)
        throw std::invalid_argument("Usage: LogMerge.exe sync|async BLOCK_BYTES MAX_OPS OUTPUT INPUT [INPUT ...]");
    std::wstring mode(argv[1]);

    if (mode != L"sync" && mode != L"async") throw std::invalid_argument("mode must be sync or async");
    auto size = positive(argv[2], "BLOCK_BYTES");
    auto limit = positive(argv[3], "MAX_OPS");

    if (size > static_cast<std::uintmax_t>((std::numeric_limits<std::streamsize>::max)()))
        throw std::invalid_argument("block size exceeds stream capacity");
    fs::path target(argv[4]);

    if (target.filename().empty()) throw std::invalid_argument("output filename is required");
    fs::path trace_path(target.wstring() + L".reads.tsv");

    if (fs::exists(target) && !fs::is_regular_file(target))
        throw std::invalid_argument("output must be a regular file");

    if (fs::exists(trace_path) && !fs::is_regular_file(trace_path))
        throw std::invalid_argument("read trace must be a regular file");

    if (fs::exists(target) && fs::exists(trace_path) && fs::equivalent(target, trace_path))
        throw std::invalid_argument("output and read trace refer to the same file");
    Paths paths;
    for (int i = 5; i < argc; ++i) {
        fs::path p(argv[i]);
        if (!fs::is_regular_file(p)) throw std::invalid_argument("cannot open input: " + utf8(p));
        if ((fs::exists(target) && fs::equivalent(p, target)) ||
            (fs::exists(trace_path) && fs::equivalent(p, trace_path)))
            throw std::invalid_argument("output or read trace overlaps input: " + utf8(p));
        paths.push_back(std::move(p));
    }
    StagedOutput staged(target);
    Trace trace(trace_path, start);
    auto reader = mode == L"sync" ? open_sync(paths, size, trace) : open_async(paths, size, limit, trace);
    std::ofstream out;
    out.exceptions(std::ios::badbit | std::ios::failbit);
    out.open(staged.file(), std::ios::binary);
    auto records = merge(*reader, paths, out);
    reader.reset();
    out.close();
    trace.close();
    staged.publish(target);
    std::cout << "peak_pending_reads=" << trace.peak_pending() << '\n';
    std::cout << "records=" << records << "\noutput=" << utf8(target) << "\nreads=" << utf8(trace_path) << '\n';
}
}
int wmain(int argc, wchar_t** argv) {
    auto start = lm::Clock::now();
    wall_time("start_local=");
    int status = 0;
    try { run(argc, argv, start); }
    catch (const std::exception& e) { std::cerr << "ERROR: " << e.what() << '\n'; status = 1; }
    wall_time("end_local=");
    auto ms = std::chrono::duration<double, std::milli>(lm::Clock::now()-start).count();
    std::cout << "elapsed_ms=" << std::fixed << std::setprecision(3) << ms << '\n';
    return status;
}
