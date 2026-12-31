// The unit of a display that paints ranges of brightness, as a mock: LevelUnit. Behind it stand the ranges of both displays, so a test can
// look at what is in them. Range 6 and 7 are Canon's zebra. What would spoil a picture fails the test: a call without the lock, a range
// that is on while its levels change, or one that goes on without a color.
#ifndef CINE_MOCK_LEVEL_UNIT_H
#define CINE_MOCK_LEVEL_UNIT_H
#include <array>

#include "fake_camera_words.h"
#include "mock_by_address.h"

struct PaintedRange {
    bool on;
    uint32_t from, to;
    std::array<uint32_t, 3> color;  // Y, Cb, Cr
};

class LevelUnit {
public:
    MOCK_METHOD(int, others_wait, ());
    MOCK_METHOD(int, others_go, ());
    MOCK_METHOD(uint32_t, level_unit, (uint32_t display, uint32_t on, uint32_t zero));
    MOCK_METHOD(uint32_t, range, (uint32_t display, uint32_t range, uint32_t mode, uint32_t direction, uint32_t c, uint32_t width, uint32_t from,
        uint32_t to));
    MOCK_METHOD(uint32_t, range_on, (uint32_t display, uint32_t range, uint32_t on));
    MOCK_METHOD(uint32_t, range_colour, (uint32_t display, uint32_t range, uint32_t y, uint32_t cb, uint32_t cr));

    inline static LevelUnit *now;

    std::array<std::array<PaintedRange, 8>, 2> ranges{};
    std::array<uint32_t, 2> on{};    // the word that switches the ranges of a display on
    bool locked = false;
    int calls = 0;                   // for the unit, both displays
    int refuses_from = 0;            // from this call on Canon refuses all of them; 0: none

    LevelUnit()
    {
        now = this;
        ON_CALL(*this, others_wait).WillByDefault([this] { locked = true; return 0; });
        ON_CALL(*this, others_go).WillByDefault([this] {
            EXPECT_TRUE(locked) << "the end of a lock that was not given";
            locked = false;
            return 0;
        });
        ON_CALL(*this, level_unit).WillByDefault([this](uint32_t display, uint32_t to, uint32_t) { return switch_unit(display, to); });
        ON_CALL(*this, range).WillByDefault([this](uint32_t display, uint32_t i, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t from, uint32_t to) {
            return set_levels(display, i, from, to);
        });
        ON_CALL(*this, range_on).WillByDefault([this](uint32_t display, uint32_t i, uint32_t to) { return switch_range(display, i, to); });
        ON_CALL(*this, range_colour).WillByDefault([this](uint32_t display, uint32_t i, uint32_t y, uint32_t cb, uint32_t cr) {
            return set_color(display, i, {y, cb, cr});
        });
    }
    ~LevelUnit() { now = nullptr; }

    int ranges_on(uint32_t display) const
    {
        return std::count_if(ranges[display].begin(), ranges[display].end(), [](const PaintedRange &range) { return range.on; });
    }

private:
    bool refused(uint32_t range)
    {
        EXPECT_TRUE(locked) << "another task can switch the display off in between";
        EXPECT_LT(range, 6u) << "a range of Canon's zebra";
        ++calls;
        return refuses_from && calls >= refuses_from;
    }

    uint32_t switch_unit(uint32_t display, uint32_t to)
    {
        if (refused(0))
            return 1;
        on[display] = to;
        return 0;
    }

    uint32_t set_levels(uint32_t display, uint32_t i, uint32_t from, uint32_t to)
    {
        if (refused(i))
            return 1;
        EXPECT_FALSE(ranges[display][i].on) << "new levels in the old color";
        EXPECT_LE(from, to);
        EXPECT_LE(to, 4095u);
        ranges[display][i].from = from;
        ranges[display][i].to = to;
        return 0;
    }

    uint32_t switch_range(uint32_t display, uint32_t i, uint32_t to)
    {
        if (refused(i))
            return 1;
        EXPECT_TRUE(!to || ranges[display][i].color[0]) << "a range without a color";
        ranges[display][i].on = to;
        return 0;
    }

    uint32_t set_color(uint32_t display, uint32_t i, std::array<uint32_t, 3> color)
    {
        if (refused(i))
            return 1;
        ranges[display][i].color = color;
        return 0;
    }
};

inline struct cine_canon canon_with_the_level_unit()
{
    struct cine_canon table = canon_that_reads();
    table.others_wait = Hand<&LevelUnit::others_wait>::over;
    table.others_go = Hand<&LevelUnit::others_go>::over;
    table.level_unit = Hand<&LevelUnit::level_unit>::over;
    table.range = Hand<&LevelUnit::range>::over;
    table.range_on = Hand<&LevelUnit::range_on>::over;
    table.range_colour = Hand<&LevelUnit::range_colour>::over;
    return table;
}

#endif
