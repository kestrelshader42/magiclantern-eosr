// A picture that stands in playback: Canon's words about it on both displays, and the picture itself, which only Canon's copy function brings.
// A place outside of the picture, or a part of the memory that can sleep, would stop a real camera: here it fails the test.
#ifndef CINE_FAKE_STILL_PICTURE_H
#define CINE_FAKE_STILL_PICTURE_H
#include "fake_live_points.h"

constexpr uint32_t STILL = 0x10000000;  // the picture in Canon's memory
constexpr uint32_t DISPLAYS = 0x006A0000, MEMORIES = 0x006B0000;
constexpr uint32_t STILL_RECORD = DISPLAYS + CINE_RECORD_STILL;
constexpr uint32_t PICTURE_NUMBER = 77;

struct Point {
    uint32_t y, cb, cr;  // codes of 10 bits
};

struct StillPicture {
    uint32_t width = 0, height = 0;
    uint32_t high = 3;                 // the part of the memory
    Point (*point)(uint32_t x) = nullptr;
    uint32_t row = 0;                  // of the picture, that is copied now
    int lines_copied = 0;
    int playback_ends_after = 0;       // so many lines, 0: never
    bool copy_is_refused = false;

    uint32_t *line(uint32_t low, uint32_t from_part, uint32_t bytes)
    {
        const uint32_t pitch = width / 2 * 5, first = (low - STILL) % pitch;
        EXPECT_TRUE(from_part >= 1 && from_part <= 3) << "this part of the memory can sleep";
        EXPECT_EQ(low % 32, 0u);
        EXPECT_EQ(bytes % 32, 0u);
        EXPECT_LT((low - STILL) / pitch, height) << "below the picture";
        EXPECT_LE(first + bytes, pitch) << "beside the picture";
        if (copy_is_refused)
            return nullptr;
        if (++lines_copied == playback_ends_after)
            words[CINE_GUI_MODE] = 0;
        row = (low - STILL) / pitch;
        for (uint32_t i = 0; i < bytes; i++)
            reinterpret_cast<uint8_t *>(copy)[i] = byte(first + i);
        return copy;
    }

private:
    uint32_t copy[CINE_STILL_BYTES / 4];

    // Two points in 5 bytes: Cb, Y, Cr, Y from the lowest bit on.
    uint8_t byte(uint32_t at) const
    {
        const Point one = point(at / 5 * 2), other = point(at / 5 * 2 + 1);
        const uint64_t bits = one.cb | uint64_t{one.y} << 10 | uint64_t{one.cr} << 20 | uint64_t{other.y} << 30;
        return uint8_t(bits >> 8 * (at % 5));
    }
};
inline StillPicture still;

inline void still_picture_is(uint32_t width, uint32_t height, Point (*point)(uint32_t x))
{
    still.width = width;
    still.height = height;
    still.point = point;
    for (uint32_t display = 0; display < 2; display++) {
        const uint32_t record = DISPLAYS + (display ? CINE_RECORD_STILL_FINDER : CINE_RECORD_STILL), memory = MEMORIES + 0x1000 * display;
        words[record] = 1;  // in use
        words[record + 4] = display;
        words[record + 8] = words[memory + 0x68] = STILL;
        words[record + 12] = words[memory + 0x6C] = still.high;
        words[record + 20] = words[record + 44] = width;
        words[record + 24] = words[record + 48] = height;
        words[record + 56] = 3;  // all codes
        words[CINE_PICTURE_MEMORIES + 4 * display] = memory;
    }
}

// One picture stands on the whole display, and nothing is over it.
inline void playback_is_open()
{
    words[CINE_GUI_MODE] = CINE_GUI_PLAYBACK;
    words[CINE_PLAYBACK_VIEW] = 1;
    words[CINE_PLAYBACK_PICTURES] = 1;
    words[CINE_PLAYBACK_PICTURE] = PICTURE_NUMBER;
    words[CINE_DISPLAY_RECORD] = DISPLAYS;
}

inline struct cine_canon canon_with_the_unit_and_a_still_picture()
{
    struct cine_canon table = canon_with_the_unit_and_live_points();
    table.still_line = [](uint32_t low, uint32_t high, uint32_t bytes) { return still.line(low, high, bytes); };
    return table;
}

#endif
