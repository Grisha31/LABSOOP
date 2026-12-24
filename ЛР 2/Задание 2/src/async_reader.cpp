#include "core.hpp"
#include <utility>
#include <boost/asio/buffer.hpp>
#include <boost/asio/co_spawn.hpp>
#include <boost/asio/io_context.hpp>
#include <boost/asio/random_access_file.hpp>
#include <boost/asio/redirect_error.hpp>
#include <boost/asio/use_awaitable.hpp>
#include <windows.h>
#include <deque>
#include <stdexcept>

namespace lm {
namespace asio = boost::asio;

class AsyncReader final : public Reader {
    struct File {
        asio::random_access_file handle;
        std::string block;
        std::uint64_t offset = 0;
        bool ready = false;
        bool eof = false;
        bool consumed_eof = false;
        std::exception_ptr error;
        File(asio::io_context& ctx, const fs::path& path) : handle(ctx) {

            HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ,
                nullptr, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr);
            if (h == INVALID_HANDLE_VALUE) {
                auto code = GetLastError();
                throw std::runtime_error("cannot open " + utf8(path) + " (Windows " + std::to_string(code) + ")");
            }
            boost::system::error_code ec;
            handle.assign(h, ec);
            if (ec) {
                CloseHandle(h);
                throw std::runtime_error(utf8(path) + ": " + ec.message());
            }
        }
    };
    asio::io_context ctx_;
    const Paths& paths_;
    const std::size_t size_, limit_;
    Trace& trace_;
    std::vector<std::unique_ptr<File>> files_;
    std::deque<std::size_t> waiting_;
    std::size_t active_ = 0;

    asio::awaitable<void> read_one(std::size_t i) {
        auto& f = *files_[i];
        boost::system::error_code ec;
        f.block.resize(size_);
        trace_.begin_read();
        auto n = co_await f.handle.async_read_some_at(f.offset, asio::buffer(f.block),
            asio::redirect_error(asio::use_awaitable, ec));
        f.eof = ec == asio::error::eof || (!ec && n == 0);
        const bool failed = ec && ec != asio::error::eof;
        trace_.completion(i, f.offset, n, failed ? ec.value() : 0, f.eof);
        if (failed) throw std::runtime_error(utf8(paths_[i]) + ": " + ec.message());
        f.offset += n;
        f.block.resize(n);
    }
    void launch_available() {
        while (active_ < limit_ && !waiting_.empty()) {
            auto i = waiting_.front();
            waiting_.pop_front();
            asio::co_spawn(ctx_, read_one(i), [this, i](std::exception_ptr error) {
                files_[i]->error = error;
                files_[i]->ready = true;
                --active_;
            });
            ++active_;
        }
    }
public:
    AsyncReader(const Paths& p, std::size_t size, std::size_t limit, Trace& trace)
        : paths_(p), size_(size), limit_(limit), trace_(trace) {
        for (const auto& path : p) files_.push_back(std::make_unique<File>(ctx_, path));
    }
    ~AsyncReader() override {
        if (ctx_.stopped()) ctx_.restart();
        ctx_.run();
    }
    void prime(std::size_t i) override { waiting_.push_back(i); }
    void pull(std::size_t i, std::string& block) override {
        auto& f = *files_[i];
        if (f.consumed_eof) { block.clear(); return; }
        if (ctx_.stopped()) ctx_.restart();
        launch_available();
        ctx_.poll();
        while (!f.ready) {
            if (ctx_.stopped()) ctx_.restart();
            launch_available();
            if (ctx_.run_one() == 0) throw std::logic_error("missing pending file read");
        }
        if (f.error) std::rethrow_exception(f.error);
        f.block.swap(block);
        f.ready = false;
        f.consumed_eof = f.eof;
        if (!f.eof) prime(i);
        launch_available();
    }
};
std::unique_ptr<Reader> open_async(const Paths& p, std::size_t size, std::size_t limit, Trace& trace) {
    return std::make_unique<AsyncReader>(p, size, limit, trace);
}
}