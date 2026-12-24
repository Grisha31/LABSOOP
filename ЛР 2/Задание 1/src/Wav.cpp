#include "Wav.h"
#include <array>
#include <stdexcept>

void validateRate(std::uint32_t rate) {
    if (rate == 0 || rate > UINT32_MAX / 2) {
        throw std::runtime_error("Sample rate must fit the mono PCM WAV byte-rate field.");
    }
}

namespace {
    void littleEndian(std::ostream& out, std::uint32_t value, unsigned bytes) {
        for (unsigned i = 0; i < bytes; ++i) {
            out.put(static_cast<char>((value >> (8 * i)) & 0xffu));
        }
    }
}

void writeWav(std::ostream& out, const std::vector<std::int16_t>& samples, std::uint32_t rate) {

    validateRate(rate);

    if (samples.size() > maxWavSamples) throw std::length_error("File exceeds RIFF limit.");

    const auto dataBytes = static_cast<std::uint32_t>(samples.size() * 2);

    out.write("RIFF", 4);
    littleEndian(out, 36 + dataBytes, 4);

    out.write("WAVEfmt ", 8);
    littleEndian(out, 16, 4);           //Размер секции fmt
    littleEndian(out, 1, 2);            //pcm
    littleEndian(out, 1, 2);            //mono
    littleEndian(out, rate, 4);
    littleEndian(out, rate * 2, 4);
    littleEndian(out, 2, 2);            //Байт на кадр
    littleEndian(out, 16, 2);           //Бит на отсчёт
    out.write("data", 4);
    littleEndian(out, dataBytes, 4);

    std::array<char, 8192> bytes;
    std::size_t used = 0;

    for (const auto sample : samples) {

        const auto bits = static_cast<std::uint16_t>(sample);
        bytes[used++] = static_cast<char>(bits & 0xff);
        bytes[used++] = static_cast<char>(bits >> 8);

        if (used == bytes.size()) {

            out.write(bytes.data(), used);
            used = 0;
        }
    }
    out.write(bytes.data(), used);
    if (!out) throw std::runtime_error("Could not write WAV data.");
}