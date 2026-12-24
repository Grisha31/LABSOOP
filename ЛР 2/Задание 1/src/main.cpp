#include "Notes.h"
#include "Synthesizer.h"
#include "Tests.h"
#include "Wav.h"
#include <charconv>
#include <chrono>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>

namespace fs = std::filesystem;
using WallClock = std::chrono::system_clock;
using Timer = std::chrono::steady_clock;

namespace {
    std::uint32_t positiveNumber(std::string_view text, const char* field) {
        std::uint32_t value{};
        const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);

        if (error != std::errc{} || end != text.data() + text.size() || value == 0) {
            throw std::invalid_argument(std::string(field) + " must be a positive integer.");
        }
        return value;
    }

    std::string timestamp(WallClock::time_point moment) {
        const auto seconds = std::chrono::floor<std::chrono::seconds>(moment);
        auto time = WallClock::to_time_t(seconds);
        std::tm local{};
        if (localtime_s(&local, &time) != 0) throw std::runtime_error("Local time unavailable.");
        std::ostringstream out;
        out << std::put_time(&local, "%Y-%m-%d %H:%M:%S") << '.'
            << std::setfill('0') << std::setw(3)
            << std::chrono::duration_cast<std::chrono::milliseconds>(moment - seconds).count();
        return out.str();
    }

    double milliseconds(Timer::time_point start, Timer::time_point end) {
        return std::chrono::duration<double, std::milli>(end - start).count();
    }

    void usage() {
        std::cout << "SynthLab <notes.txt> <rate> <output.wav> <single|unsafe|sync> <threads>\n"
            "SynthLab --self-test\n"
            "Example: SynthLab examples/notes.txt 44100 demo.wav sync 4\n";
    }
}

int wmain(int argc, wchar_t* argv[]) {

    const auto wallStart = WallClock::now();
    const auto start = Timer::now();

    try {
        if (argc == 2 && std::wstring_view(argv[1]) == L"--self-test") return runTests();
        if (argc == 2 && std::wstring_view(argv[1]) == L"--help") { usage(); return 0; }
        if (argc != 6) { usage(); return 2; }

        const fs::path inputPath(argv[1]), outputPath(argv[3]);
        const auto rate = positiveNumber(fs::path(argv[2]).string(), "Sample rate");

        const auto modeName = fs::path(argv[4]).string();
        const auto mode = parseMode(modeName);

        const auto workers = positiveNumber(fs::path(argv[5]).string(), "Thread count");
        validateRate(rate);

        std::ifstream input(inputPath);
        if (!input) throw std::runtime_error("Cannot open input notes file.");

        if (fs::exists(outputPath) && fs::equivalent(inputPath, outputPath)) {
            throw std::runtime_error("Input and output point to the same file.");
        }

        const auto notes = readNotes(input);

        const auto synthStart = Timer::now();
        const Audio audio = synthesize(notes, rate, mode, workers);
        const auto synthEnd = Timer::now();

        std::ofstream output(outputPath, std::ios::binary);
        if (!output) throw std::runtime_error("Cannot open output WAV file.");

        writeWav(output, audio.pcm, rate);
        output.close();

        if (!output) throw std::runtime_error("Could not finish writing WAV file.");

        const auto end = Timer::now();
        const auto wallEnd = WallClock::now();
        auto pathUtf8 = outputPath.u8string();

        std::cout << std::fixed << std::setprecision(3)
            << "started=" << timestamp(wallStart) << '\n'
            << "finished=" << timestamp(wallEnd) << '\n'
            << "total_ms=" << milliseconds(start, end) << '\n'
            << "synthesis_ms=" << milliseconds(synthStart, synthEnd) << '\n'
            << "mode=" << modeName << '\n' << "requested_workers=" << workers << '\n'
            << "actual_workers=" << audio.workers << '\n' << "sample_rate=" << rate << '\n'
            << "notes=" << notes.size() << '\n' << "duration_ms=" << audio.durationMs << '\n'
            << "samples=" << audio.pcm.size() << '\n' << "peak_before_clip=" << audio.peak << '\n'
            << "wav=" << std::string(pathUtf8.begin(), pathUtf8.end()) << '\n';
        return 0;

    }
    catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << '\n';
        return 1;
    }
}