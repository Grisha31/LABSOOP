#include "Notes.h"
#include <cctype>
#include <cmath>
#include <locale>
#include <sstream>
#include <stdexcept>
#include <string>

std::vector<Note> readNotes(std::istream& input) {
    std::vector<Note> notes;
    std::string line;
    std::size_t lineNumber = 0;
    while (std::getline(input, line)) {
        ++lineNumber;
        if (lineNumber == 1 && line.starts_with("\xEF\xBB\xBF")) {
            line.erase(0, 3);
        }

        line = line.substr(0, line.find('#'));

        std::istringstream row(line);
        row.imbue(std::locale::classic());
        row >> std::ws;
        if (row.eof()) continue;

        int midi = 0;
        std::int64_t start = 0, duration = 0;
        double volume = 0.0;
        std::string extra;

        const bool fieldsRead = (row >> midi) && std::isspace(row.peek()) && (row >> start) && std::isspace(row.peek()) && (row >> duration) && std::isspace(row.peek()) && (row >> volume);

        if (!fieldsRead || (row >> extra) || midi < 0 || midi > 127 || start < 0 || duration < 0 || !std::isfinite(volume) || volume < 0.0 || volume > 1.0) {
            throw std::runtime_error("Invalid note on line " + std::to_string(lineNumber)
                + ". Expected: MIDI[0..127] start_ms>=0 duration_ms>=0 volume[0..1].");
        }

        notes.push_back({ midi, static_cast<std::uint64_t>(start), static_cast<std::uint64_t>(duration), volume });
    }
    if (input.bad()) throw std::runtime_error("Error reading the notes file.");
    return notes;
}