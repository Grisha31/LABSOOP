#pragma once
#include "Notes.h"
#include <cstddef>
#include <string_view>

enum class Mode { single, unsafe, sync };

Mode parseMode(std::string_view name);

struct Audio {
    std::vector<std::int16_t> pcm;
    std::uint64_t durationMs = 0;
    std::uint64_t peak = 0;
    std::size_t workers = 0;
};

double midiFrequency(int midi);
std::uint64_t sampleIndex(std::uint64_t ms, std::uint32_t rate);

Audio synthesize(const std::vector<Note>& notes, std::uint32_t rate, Mode mode, std::size_t requestedWorkers);