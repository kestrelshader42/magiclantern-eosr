// What the page Cine keeps after power off. A module saves only what stands in its list at the end of cine_page.c: a setting that is
// missing there would be lost without a word.
// How to run it: README.md
// FROM: cine_page.c cine_page_rows.c fake_cine_page.c fake_magic_lantern.c cine_menu_settings.c cine_memory.c cine_testkit_log.c cine_crc.c
// FROM: cine_waveform.c cine_waveform_driver.c cine_waveform_layer_driver.c cine_waveform_program.c cine_waveform_open_driver.c cine_waveform_plan.c cine_scale.c cine_trace.c
// FROM: cine_drawn.c cine_cie.c cine_false_color.c cine_level_ranges_driver.c cine_markers.c cine_markers_plan.c
#include "fake_cine_page.h"
#include <algorithm>
#include <fstream>
#include <regex>
#include <set>

using testing::Each;
using testing::Gt;
using testing::IsEmpty;
using testing::NotNull;
using testing::SizeIs;
using testing::UnorderedElementsAreArray;
using testing::Values;
using testing::WithParamInterface;

extern "C" void cine_page_config_redirect(const int *from, int *to);

using Names = std::vector<std::string>;

static std::vector<saved_setting> saved_settings()
{
    std::vector<saved_setting> all;
    saved_setting one;
    for (uint32_t i = 0; saved_setting_at(i, &one); i++)
        all.push_back(one);
    return all;
}

static Names saved_names()
{
    Names names;
    for (const saved_setting &one : saved_settings())
        names.push_back(one.name);
    return names;
}

static std::set<const int *> saved_places()
{
    std::set<const int *> places;
    for (const saved_setting &one : saved_settings())
        places.insert(one.place);
    return places;
}

static Names saved_where(bool (*is_wrong)(const saved_setting &))
{
    Names found;
    for (const saved_setting &one : saved_settings())
        if (is_wrong(one))
            found.push_back(one.name);
    return found;
}

static int times_saved(const int *place)
{
    const std::vector<saved_setting> all = saved_settings();
    return std::count_if(all.begin(), all.end(), [=](const saved_setting &one) { return one.place == place; });
}

// ---- the list ----

// Of a user marker the source has one line for all three, with #n for the number.
static Names names_in_the_source()
{
    static const std::regex setting(R"re(CONFIG_(?:INT|ARRAY_ELEMENT)\("([^"]+)"(?: #n "([^"]+)")?)re");
    std::ifstream source("modules/cine/src/menu/cine_page.c");
    Names names;
    std::smatch found;
    for (std::string line; std::getline(source, line);) {
        if (!std::regex_search(line, found, setting))
            continue;
        if (!found[2].matched)
            names.push_back(found[1]);
        else
            for (const char *number : {"1", "2", "3"})
                names.push_back(found[1].str() + number + found[2].str());
    }
    return names;
}

TEST_F(CinePage, SavesEachSettingOfItsSource)
{
    const Names names = names_in_the_source();

    ASSERT_THAT(names, SizeIs(Gt(10u)));
    EXPECT_THAT(saved_names(), UnorderedElementsAreArray(names));
}

TEST_F(CinePage, SavesNoTwoSettingsUnderOneName)
{
    const Names names = saved_names();

    EXPECT_THAT(std::set<std::string>(names.begin(), names.end()), SizeIs(names.size()));
}

TEST_F(CinePage, SavesNoPlaceTwice)
{
    EXPECT_THAT(saved_places(), SizeIs(saved_settings().size()));
}

TEST_F(CinePage, SavesUnderNamesThatFitIntoTheFile)
{
    EXPECT_THAT(saved_where([](const saved_setting &one) { return strlen(one.name) >= 32; }), IsEmpty());
}

TEST_F(CinePage, BeginsWithTheValuesOfANewCamera)
{
    EXPECT_THAT(saved_where([](const saved_setting &one) { return *one.place != one.first; }), IsEmpty());
}

// ---- everything that the user can change is in it ----

static std::vector<int> times_saved_each(uint32_t count, int *(*find)(uint32_t))
{
    std::vector<int> times;
    for (uint32_t i = 0; i < count; i++)
        times.push_back(times_saved(find(i)));
    return times;
}

static Names rows_not_saved_once()
{
    Names lost;
    for (const page_row &row : rows_of_the_page())
        if (row.value && times_saved(row.value) != 1)
            lost.push_back(full_name(row));
    return lost;
}

TEST_F(CinePage, SavesEachRow)
{
    EXPECT_THAT(rows_not_saved_once(), IsEmpty());
}

TEST_F(CinePage, SavesEachSettingOfTheCanonStyleMenu)
{
    EXPECT_THAT(times_saved_each(CINE_SETTINGS, cine_page_setting_find), Each(1));
}

TEST_F(CinePage, SavesWhatHasNoRowInTheCanonStyleMenu)
{
    EXPECT_THAT(times_saved_each(CINE_OTHERS, cine_page_extra_setting_find), Each(1));
}

TEST_F(CinePage, SavesTheMarkersForAll)
{
    EXPECT_THAT(times_saved_each(MARKERS_COMMON,
        [](uint32_t i) { return cine_page_marker_setting_find(MARKER_USERS, i); }), Each(1));
}

TEST_F(CinePage, SavesEachUserMarker)
{
    EXPECT_THAT(times_saved_each(MARKER_USERS * MARKER_SETTINGS,
        [](uint32_t i) { return cine_page_marker_setting_find(i / MARKER_SETTINGS, i % MARKER_SETTINGS); }), Each(1));
}

TEST_F(CinePage, SavesWhichBuildHasPassedTheMemoryCheck)
{
    EXPECT_EQ(times_saved(&cine_unchanged_build), 1);
}

// ---- during the Cine self-test the file gets the user's value from another place ----

class RedirectedSetting : public CinePage {
protected:
    RedirectedSetting() { cine_page_config_redirect(&place, &of_the_user); }
    int &place = setting(CINE_SET_WAVEFORM_SIZE);
    int of_the_user = CINE_SIZE_TWICE;
};

TEST_F(RedirectedSetting, IsSavedFromTheOtherPlace)
{
    EXPECT_EQ(times_saved(&of_the_user), 1);
    EXPECT_EQ(times_saved(&place), 0);
}

TEST_F(RedirectedSetting, StaysThereWhenItIsRedirectedTwice)
{
    cine_page_config_redirect(&place, &of_the_user);

    EXPECT_EQ(times_saved(&of_the_user), 1);
}

TEST_F(RedirectedSetting, IsSavedFromItsOwnPlaceAgain)
{
    cine_page_config_redirect(&of_the_user, &place);

    EXPECT_EQ(times_saved(&place), 1);
    EXPECT_EQ(times_saved(&of_the_user), 0);
}

// ---- one place for both menus ----

static const page_row *row_of(const int *place)
{
    static const std::vector<page_row> rows = rows_of_the_page();
    const auto found = std::find_if(rows.begin(), rows.end(), [=](const page_row &row) { return row.value == place; });
    return found == rows.end() ? nullptr : &*found;
}

class SettingOfBothMenus : public CinePage, public WithParamInterface<uint32_t> {};

INSTANTIATE_TEST_SUITE_P(Number, SettingOfBothMenus, testing::Range(0u, uint32_t(CINE_SETTINGS)),
    testing::PrintToStringParamName());

TEST_P(SettingOfBothMenus, HasTheSameNumberOfValuesInBoth)
{
    const page_row *const row = row_of(cine_page_setting_find(GetParam()));

    ASSERT_THAT(row, NotNull());
    EXPECT_EQ(uint32_t(row->max - row->min + 1), cine_setting_choices_count(GetParam()));
}

static std::set<const int *> places_of_the_settings()
{
    std::set<const int *> places;
    for (uint32_t i = 0; i < CINE_SETTINGS; i++)
        places.insert(cine_page_setting_find(i));
    return places;
}

TEST_F(CinePage, NoTwoSettingsShareAPlace)
{
    EXPECT_THAT(places_of_the_settings(), SizeIs(size_t(CINE_SETTINGS)));
}

// The Canon-style menu sets these on pages with a number. Which row has the same place is seen by what changes.
static const page_row *row_changed_by(uint32_t number, int from, int to)
{
    const std::vector<page_row> rows = rows_of_the_page();
    std::vector<int> before;
    cine_marker_choose(number, from);
    for (const page_row &row : rows)
        before.push_back(row.value ? *row.value : 0);
    cine_marker_choose(number, to);
    for (size_t i = 0; i < rows.size(); i++)
        if (rows[i].value && *rows[i].value != before[i])
            return row_of(rows[i].value);
    return nullptr;
}

class NumberOfAMarker : public CinePage, public WithParamInterface<uint32_t> {};

INSTANTIATE_TEST_SUITE_P(Number, NumberOfAMarker, testing::Range(0u, uint32_t(CINE_MARKER_NUMBERS)),
    testing::PrintToStringParamName());

TEST_P(NumberOfAMarker, HasTheSameRangeInBothMenus)
{
    const cine_number range = cine_marker_range(GetParam());

    const page_row *const row = row_changed_by(GetParam(), range.lowest, range.highest);

    ASSERT_THAT(row, NotNull());
    EXPECT_EQ(row->min, range.lowest);
    EXPECT_EQ(row->max, range.highest);
}

TEST_F(CinePage, HasRowsForTheEntryInCanonsMenuAndForTheLine)
{
    EXPECT_THAT(row_of(&other(CINE_OTHER_ENTRY)), NotNull());
    EXPECT_THAT(row_of(&other(CINE_OTHER_LINE)), NotNull());
}

// ---- when it is saved ----

// Magic Lantern writes the file with its next look at config_dirty. The page waits 2 seconds, so that one turn of a dial is
// one write.
class ChangeOutsideTheMenu : public CinePage {
protected:
    ChangeOutsideTheMenu()
    {
        pass_time(3000);
        config_dirty = 0;
    }
    static void change(int kind) { cine_setting_choose(CINE_SET_SCOPE_KIND, kind); }
    static void tick_at(uint32_t clock)
    {
        ml.clock = int(clock);
        cine_page_tick();
    }
};

TEST_F(ChangeOutsideTheMenu, IsTheOnlyReasonToSave)
{
    pass_time(5000);

    EXPECT_EQ(config_dirty, 0);
}

TEST_F(ChangeOutsideTheMenu, IsNotSavedAtOnce)
{
    change(CINE_KIND_VECTOR);

    pass_time(1500);

    EXPECT_EQ(config_dirty, 0);
}

TEST_F(ChangeOutsideTheMenu, IsSavedAfterTwoSeconds)
{
    change(CINE_KIND_VECTOR);

    pass_time(2500);

    EXPECT_EQ(config_dirty, 1);
}

TEST_F(ChangeOutsideTheMenu, BeginsTheWaitAnew)
{
    change(CINE_KIND_VECTOR);
    pass_time(1000);
    change(CINE_KIND_CIE);

    pass_time(1500);

    EXPECT_EQ(config_dirty, 0);
}

TEST_F(ChangeOutsideTheMenu, IsSavedAfterTheLastOne)
{
    change(CINE_KIND_VECTOR);
    pass_time(1000);
    change(CINE_KIND_CIE);

    pass_time(2500);

    EXPECT_EQ(config_dirty, 1);
}

TEST_F(ChangeOutsideTheMenu, IsSavedOnce)
{
    change(CINE_KIND_VECTOR);
    pass_time(2500);
    config_dirty = 0;

    pass_time(10000);

    EXPECT_EQ(config_dirty, 0);
}

// The clock in milliseconds runs over after 25 days.
class ChangeWhileTheClockRunsOver : public ChangeOutsideTheMenu {
protected:
    ChangeWhileTheClockRunsOver()
    {
        tick_at(0x7FFFFFF0u);
        config_dirty = 0;
        change(CINE_KIND_VECTOR);
        cine_page_tick();
    }
};

TEST_F(ChangeWhileTheClockRunsOver, IsNotSavedAtOnce)
{
    tick_at(0x80000400u);

    EXPECT_EQ(config_dirty, 0);
}

TEST_F(ChangeWhileTheClockRunsOver, IsSavedAfterTwoSeconds)
{
    tick_at(0x80000400u);

    tick_at(0x80000800u);

    EXPECT_EQ(config_dirty, 1);
}
