#include "Tests.h"
#include "Notes.h"
#include "Synthesizer.h"
#include "Wav.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>

namespace {
    void require(bool ok, const char* detail) {
        if (!ok) throw std::runtime_error(detail);
    }
    template<class F> void expectFailure(F operation) {
        try { operation(); }
        catch (const std::exception&) { return; }
        throw std::runtime_error("Expected an error.");
    }

    void reader() {
        std::istringstream in("\xEF\xBB\xBF# notes\n127 5 0 1 # end\n\n0 0 50 0\n");
        auto n = readNotes(in);
        require(n.size() == 2 && n[0].midi == 127 && n[0].startMs == 5
            && n[0].durationMs == 0 && n[0].volume == 1 && n[1].midi == 0, "Parsed fields");
        for (auto row : { "128 0 1 1", "-1 0 1 1", "69 -1 5 1", "69 0 -1 1",
                         "69 0 5 1.1", "69 0 5 -0.1", "69 0 5 nan", "69 1", "69 1 2.5",
                         "69 1 2 0 x" }) {
            std::istringstream bad(std::string("# heading\n") + row);
            try { (void)readNotes(bad); }
            catch (const std::runtime_error& e) {
                require(std::string(e.what()).find("line 2") != std::string::npos, "Line number");
                continue;
            }
            throw std::runtime_error("Invalid note accepted.");
        }
    }

    void boundaries() {
        require(midiFrequency(69) == 440.0 && midiFrequency(81) == 880.0, "Octave");
        require(std::abs(midiFrequency(60) - 261.625565) < 0.000001, "Fractional semitone ratio");
        require(sampleIndex(9, 44100) == 396 && sampleIndex(10, 44100) == 441, "Floor");
        expectFailure([] { sampleIndex(UINT64_MAX, 44100); });
        expectFailure([] { validateRate(0); });
        expectFailure([] { validateRate(UINT32_MAX); });
        expectFailure([] { parseMode("many"); });
        expectFailure([] { synthesize({}, 1760, Mode::sync, 0); });
    }

    void reference() {
        const std::vector<Note> notes{ { 69, 0, 100, 1.0 },{ 69, 0, 100, 1.0 } };
        const auto ref = synthesize(notes, 1760, Mode::single, 1);
        require(ref.pcm.size() == 176 && ref.durationMs == 100 && ref.peak == 65534, "Reference stats");
        const std::array<int, 4> expected{ 0, 32767, 0, -32768 };
        for (std::size_t i = 0; i < ref.pcm.size(); ++i)
            require(ref.pcm[i] == expected[i % 4], "Reference PCM");
        for (auto count : { 1, 2, 4, 8 }) {
            auto other = synthesize(notes, 1760, Mode::sync, count);
            require(ref.pcm == other.pcm && ref.peak == other.peak, "Synchronized mix");
            require(other.workers == std::min(count, 2), "Actual worker count");
        }
        require(ref.pcm == synthesize(notes, 1760, Mode::unsafe, 1).pcm, "One worker");
    }

    void timing() {
        const std::vector<Note> notes{ { 69, 250, 250, 0.5 },{ 69, 0, 125, 0 },{ 60, 12, 0, 1 } };
        const auto result = synthesize(notes, 1760, Mode::single, 1);
        require(result.durationMs == 500 && result.pcm.size() == 880, "Unsorted timeline");
        require(std::all_of(result.pcm.begin(), result.pcm.begin() + 441,
            [](auto s) { return s == 0; }), "Silence and local time origin");
        require(result.pcm[441] == 16384 && result.peak == 16384, "Volume and local phase");
        require(synthesize({}, 44100, Mode::sync, 8).pcm.empty(), "Empty piece");
        require(synthesize({ { 69, 0, 0, 1 } }, 44100, Mode::single, 1).pcm.empty(), "Zero length");
        const std::vector<Note> separate{ { 60, 200, 100, 1 },{ 69, 0, 200, 1 } };
        require(synthesize(separate, 44100, Mode::single, 1).pcm ==
            synthesize(separate, 44100, Mode::unsafe, 2).pcm, "Disjoint notes");
    }

    void longMix() {
        std::vector<Note> notes;
        for (int i = 0; i < 31; ++i)
            notes.push_back({ 48 + i, static_cast<unsigned>(i % 7), 260, 0.45 });
        auto ref = synthesize(notes, 44100, Mode::single, 1);
        std::reverse(notes.begin(), notes.end());
        for (auto workers : { 1, 2, 4, 8 }) {
            const auto mix = synthesize(notes, 44100, Mode::sync, workers);
            require(mix.pcm == ref.pcm && mix.peak == ref.peak, "Order and overlap");
        }
    }

    void wav() {
        const std::vector<std::int16_t> pcm{ 0, 32767, 0, -32768 };
        std::ostringstream out(std::ios::out | std::ios::binary);
        writeWav(out, pcm, 1760);
        const auto bytes = out.str();
        require(bytes.size() == 52 && bytes.substr(0, 4) == "RIFF"
            && bytes.substr(8, 8) == "WAVEfmt " && bytes.substr(36, 4) == "data", "RIFF chunks");
        auto number = [&](int offset, int width) {
            std::uint32_t v = 0;
            for (int i = 0; i < width; ++i)
                v |= static_cast<std::uint32_t>(static_cast<unsigned char>(bytes[offset + i])) << (8 * i);
            return v;
            };
        require(number(4, 4) == 44 && number(16, 4) == 16 && number(20, 2) == 1
            && number(22, 2) == 1 && number(24, 4) == 1760 && number(28, 4) == 3520
            && number(32, 2) == 2 && number(34, 2) == 16 && number(40, 4) == 8, "PCM header");
        require(number(44, 2) == 0 && number(46, 2) == 32767
            && number(48, 2) == 0 && number(50, 2) == 32768, "PCM byte order");
    }

    int runGroup(const char* name, void test()) {
        try {
            test();
            std::cout << "[PASS] " << name << '\n';
            return 0;
        }
        catch (const std::exception& error) {
            std::cerr << "[FAIL] " << name << " - " << error.what() << '\n';
            return 1;
        }
    }
}

int runTests() {
    int failures = 0;
    failures += runGroup("reader", reader);
    failures += runGroup("MIDI and boundaries", boundaries);
    failures += runGroup("reference PCM", reference);
    failures += runGroup("timing and silence", timing);
    failures += runGroup("concurrent mix and order", longMix);
    failures += runGroup("WAV layout", wav);

    std::cout << (6 - failures) << "/6 test groups passed\n";
    return failures == 0 ? 0 : 1;
}