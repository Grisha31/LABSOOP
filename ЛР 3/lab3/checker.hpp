#pragma once
#include "models.hpp"
#include <boost/multiprecision/cpp_dec_float.hpp>
#include <charconv>
#include <cmath>

//Strategy. Сервис вызывает один и тот же метод для всех видов заданий.
class Checker {
public:
    virtual ~Checker() = default;
    virtual void validate(const std::string&) const {}
    virtual bool check(const std::string& expected, const std::string& answer) const = 0;
};

class ExactChecker : public Checker {
public:
    bool check(const std::string& expected, const std::string& answer) const override {
        return expected == answer;
    }
};

class TextChecker : public Checker {
    // Меняем копию строки. В истории останется исходный ответ.
    static std::string normalize(std::string text) {
        auto first = text.find_first_not_of(' ');
        if (first == std::string::npos) return "";
        auto last = text.find_last_not_of(' ');
        text = text.substr(first, last - first + 1);
        for (char& c : text) {
            if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
        }
        return text;
    }

public:
    bool check(const std::string& expected, const std::string& answer) const override {
        return normalize(expected) == normalize(answer);
    }
};

class NumericChecker : public Checker {
    // 4096 символов ответа плюс запас на разницу порядков чисел.
    using Decimal = boost::multiprecision::number<boost::multiprecision::cpp_dec_float<5000>>;

    static bool parse(const std::string& text, Decimal& number) {
        if (text.empty() || text.starts_with("+-")) return false;
        const char* begin = text.data();
        const char* end = begin + text.size();
        if (*begin == '+') ++begin;

        // Проверяем всю запись и конечность числа, включая научную запись 1.2e-3.
        double value = 0;
        auto parsed = std::from_chars(begin, end, value);
        if (parsed.ec != std::errc{} || parsed.ptr != end || !std::isfinite(value))
            return false;

        // Для сравнения берём исходные цифры, чтобы 1.01 - 1 было ровно 0.01.
        number = (value == 0) ? Decimal(0) : Decimal(text);
        return true;
    }

public:
    void validate(const std::string& expected) const override {
        Decimal number;
        if (!parse(expected, number)) throw Invalid("Expected a finite number");
    }

    bool check(const std::string& expected, const std::string& answer) const override {
        Decimal a, b;
        if (!parse(expected, a) || !parse(answer, b)) return false;
        return boost::multiprecision::abs(a - b) <= Decimal("0.01");
    }
};

inline const Checker& checker_for(const std::string& kind) {
    static const ExactChecker exact;
    static const TextChecker ascii;
    static const NumericChecker numeric;
    if (kind == "exact") return exact;
    if (kind == "ascii") return ascii;
    if (kind == "numeric") return numeric;
    throw Invalid("Unknown kind");
}