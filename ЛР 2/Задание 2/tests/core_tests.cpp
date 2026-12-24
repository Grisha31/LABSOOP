#include "core.hpp"
#include <iostream>
#include <sstream>
#include <stdexcept>
using namespace lm;

void check(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}
class MemoryReader final : public Reader {
    const std::vector<std::string>& sources_;
    std::size_t size_;
    std::vector<std::size_t> offsets_;
public:
    MemoryReader(const std::vector<std::string>& sources, std::size_t size)
        : sources_(sources), size_(size), offsets_(sources.size()) {}
    void prime(std::size_t) override {}
    void pull(std::size_t i, std::string& b) override {
        b = sources_[i].substr(offsets_[i], size_);
        offsets_[i] += b.size();
    }
};
int main() {
    try {
        check(parse("-9223372036854775808 x").timestamp == INT64_MIN, "min int64");
        check(parse("+9223372036854775807\tx").timestamp == INT64_MAX, "max int64");
        check(parse("001  message text").line == "001  message text", "preserve raw line");
        check(parse("001  message text").timestamp == 1, "leading zeros");
        for (auto s : {"", "  missing", "123", "12x msg", "9223372036854775808 x",
                        "-9223372036854775809 x", "+-3 msg", "+ x", "1.5 x"}) {
            bool rejected = false;
            try { parse(s); } catch (const std::invalid_argument&) { rejected = true; }
            check(rejected, "bad record accepted");
        }
        const std::vector<std::string> files{"\xEF\xBB\xBF-1 a\r\n2 b\n2 c\n", "\xEF\xBB\xBF", "-4 d\n2 e"};
        for (std::size_t n = 1; n <= 25; ++n) {
            MemoryReader r(files, n);
            std::ostringstream result;
            check(merge(r, {"A","empty","B"}, result) == 5, "record count");
            check(result.str() == "-4 d\n-1 a\n2 b\n2 c\n2 e\n", "stable merge across boundaries");
        }
        std::cout << "Core tests passed\n";
        return 0;
    } catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
