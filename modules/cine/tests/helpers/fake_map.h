// A map of the waveform unit in the memory of the PC: cells of 10 bits, packed without gaps, 8 bits with the count and above 2 bits with the
// quarter of the line. A test can look at it as at a drawing: '#' is a cell of the scale.
#ifndef CINE_FAKE_MAP_H
#define CINE_FAKE_MAP_H
#include <gmock/gmock.h>
#include <cstdint>
#include <string>
#include <vector>

extern "C" {
#include "cine_waveform.h"
}

class FakeMap {
public:
    static constexpr uint32_t WORDS = 512 * 128 * 10 / 32;  // 256 x 256 cells are as many

    explicit FakeMap(uint32_t cells_in_a_line, uint32_t count = 0) : line(cells_in_a_line), memory(GUARD + WORDS + GUARD, UNTOUCHED)
    {
        std::fill_n(words(), WORDS, 0u);
        for (uint32_t cell = 0; cell < WORDS * 32 / 10; cell++)
            put(cell, count | cell % line * 4 / line << 8);
    }
    // A copy of what lies in the memory of the camera now.
    static FakeMap copy_of(const std::vector<uint32_t> &memory, uint32_t cells_in_a_line)
    {
        FakeMap map(cells_in_a_line);
        std::copy_n(memory.begin(), WORDS, map.words());
        return map;
    }
    ~FakeMap()
    {
        for (uint32_t i = 0; i < GUARD; i++)
            EXPECT_TRUE(memory[i] == UNTOUCHED && memory[GUARD + WORDS + i] == UNTOUCHED) << "written beside the map";
    }

    uint32_t *words() { return memory.data() + GUARD; }
    uint32_t lines() const { return WORDS * 32 / 10 / line; }

    uint32_t count(uint32_t x, uint32_t y) const { return get(y * line + x) & 0xFF; }
    uint32_t quarter(uint32_t x, uint32_t y) const { return get(y * line + x) >> 8; }
    void set_count(uint32_t x, uint32_t y, uint32_t count) { put(y * line + x, count | quarter(x, y) << 8); }

    // The cells of a line with this count, as '#', the others as '.'.
    std::string row(uint32_t y, uint32_t from, uint32_t many, uint32_t count = CINE_SECOND) const
    {
        std::string row;
        for (uint32_t x = from; x < from + many; x++)
            row += this->count(x, y) == count ? '#' : '.';
        return row;
    }

    // A letter of 5 x 7 points. Each point is "wide" cells wide and "tall" lines high.
    std::vector<std::string> letter(uint32_t x, uint32_t y, uint32_t wide, uint32_t tall, uint32_t count = CINE_SECOND) const
    {
        std::vector<std::string> rows;
        for (uint32_t row = 0; row < 7; row++) {
            rows.emplace_back();
            for (uint32_t column = 0; column < 5; column++)
                rows.back() += this->count(x + column * wide, y + row * tall) == count ? '#' : '.';
        }
        return rows;
    }

    // The lines that have a cell of the scale in one of these columns.
    std::vector<uint32_t> lines_drawn(uint32_t from, uint32_t many) const
    {
        std::vector<uint32_t> drawn;
        for (uint32_t y = 0; y < lines(); y++)
            if (row(y, from, many).find('#') != std::string::npos)
                drawn.push_back(y);
        return drawn;
    }

    uint32_t cells_with(uint32_t count) const
    {
        uint32_t many = 0;
        for (uint32_t cell = 0; cell < line * lines(); cell++)
            many += (get(cell) & 0xFF) == count;
        return many;
    }

private:
    static constexpr uint32_t GUARD = 64, UNTOUCHED = 0x5A5A5A5A;
    uint32_t line;
    std::vector<uint32_t> memory;

    // In a word, the count stands above the two bits of the quarter.
    uint32_t get(uint32_t cell) const
    {
        const uint32_t *at = memory.data() + GUARD + cell * 10 / 32;
        const uint32_t bits = (at[0] | uint64_t{at[1]} << 32) >> cell * 10 % 32 & 0x3FF;
        return bits >> 2 | (bits & 3) << 8;
    }
    void put(uint32_t cell, uint32_t value)
    {
        uint32_t *at = words() + cell * 10 / 32;
        const uint32_t up = cell * 10 % 32;
        const uint64_t bits = (value & 0xFF) << 2 | value >> 8;
        const uint64_t both = ((at[0] | uint64_t{at[1]} << 32) & ~(uint64_t{0x3FF} << up)) | bits << up;
        at[0] = uint32_t(both);
        if (up > 22)
            at[1] = uint32_t(both >> 32);
    }
};

#endif
