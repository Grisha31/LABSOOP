#include "Synthesizer.h"
#include "Wav.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <mutex>
#include <numbers>
#include <stdexcept>
#include <thread>

Mode parseMode(std::string_view name) {
    if (name == "single") return Mode::single;
    if (name == "unsafe") return Mode::unsafe;
    if (name == "sync") return Mode::sync;
    throw std::invalid_argument("Mode must be single, unsafe or sync.");
}

double midiFrequency(int midi) { //формула 1
    return 440.0 * std::exp2((midi - 69) / 12.0);
}

std::uint64_t sampleIndex(std::uint64_t ms, std::uint32_t rate) {

    validateRate(rate);

    const auto seconds = ms / 1000;

    if (seconds > maxWavSamples / rate) throw std::length_error("Composition exceeds RIFF limit.");

    const auto index = seconds * rate + (ms % 1000) * rate / 1000;

    if (index > maxWavSamples) throw std::length_error("Composition exceeds RIFF limit.");

    return index;
}

namespace {

    struct Voice {
        std::size_t first, end;
        double frequency, gain;
    };

    using MixBuffer = std::vector<std::int64_t>;

    void addVoice(const Voice& voice, std::uint32_t rate, MixBuffer& mix, std::mutex* mixMutex) {

        for (std::size_t sample = voice.first; sample < voice.end; ++sample) {
            const double t = static_cast<double>(sample - voice.first) / rate;
            const double phase = 2.0 * std::numbers::pi * voice.frequency * t;
            const std::int64_t contribution = std::llround(voice.gain * std::sin(phase));//формула 2

            if (mixMutex != nullptr) {
                std::lock_guard guard(*mixMutex);
                mix[sample] += contribution;
            }
            else {
                mix[sample] += contribution;
            }
        }
    }

    void mixWorker(std::size_t worker, std::size_t workerCount, const std::vector<Voice>& voices, std::uint32_t rate, MixBuffer& mix, std::mutex* mixMutex) {
        for (std::size_t i = worker; i < voices.size(); i += workerCount) {
            addVoice(voices[i], rate, mix, mixMutex);
        }
    }
}

Audio synthesize(const std::vector<Note>& notes, std::uint32_t rate, Mode mode, std::size_t requestedWorkers) {

    validateRate(rate);

    if (requestedWorkers == 0) throw std::invalid_argument("Thread count must be positive.");
    if (notes.size() > INT64_MAX / 32767ull) throw std::length_error("Too many notes to mix.");

    Audio result;
    std::vector<Voice> voices;
    voices.reserve(notes.size());
    std::size_t sampleCount = 0;

    for (const auto& n : notes) {

        if (n.startMs > UINT64_MAX - n.durationMs) throw std::overflow_error("Note end overflow.");

        const auto endMs = n.startMs + n.durationMs;

        const auto first = static_cast<std::size_t>(sampleIndex(n.startMs, rate));
        const auto end = static_cast<std::size_t>(sampleIndex(endMs, rate));

        result.durationMs = std::max(result.durationMs, endMs);
        sampleCount = std::max(sampleCount, end);
        voices.push_back({ first, end, midiFrequency(n.midi), 32767.0 * n.volume });
    }

    MixBuffer mix(sampleCount, 0);

    if (mode == Mode::single) {

        result.workers = 1;
        for (const auto& voice : voices) addVoice(voice, rate, mix, nullptr);

    }
    else {

        result.workers = std::min(requestedWorkers, voices.size());

        std::mutex mixMutex;
        std::mutex* lock = nullptr;
        if (mode == Mode::sync) lock = &mixMutex;

        std::vector<std::jthread> threads;

        for (std::size_t worker = 0; worker < result.workers; ++worker) {
            threads.emplace_back(mixWorker, worker, result.workers, std::cref(voices), rate, std::ref(mix), lock);
        }
    }

    result.pcm.reserve(sampleCount);
    for (const auto sum : mix) {
        const auto magnitude = static_cast<std::uint64_t>(std::abs(sum));
        result.peak = std::max(result.peak, magnitude);
        result.pcm.push_back(static_cast<std::int16_t>(std::clamp<std::int64_t>(sum, -32768, 32767)));
    }
    return result;
}