#pragma once
#include <cstdint>
#include <ostream>
#include <vector>

inline constexpr std::uint64_t maxWavSamples = (UINT32_MAX - 36ull) / 2;

void validateRate(std::uint32_t rate);

void writeWav(std::ostream& output, const std::vector<std::int16_t>& samples, std::uint32_t rate);