#pragma once
#include <cstdint>
#include <istream>
#include <vector>

struct Note {
    int midi;
    std::uint64_t startMs;
    std::uint64_t durationMs;
    double volume;
};

std::vector<Note> readNotes(std::istream& input);