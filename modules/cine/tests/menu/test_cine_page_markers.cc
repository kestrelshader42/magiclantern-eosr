// The markers on the page Cine: which ones are passed on to be drawn, and what their rows say. What they look like is in
// test_cine_markers.cc.
// How to run it: README.md
// FROM: cine_page.c cine_page_rows.c fake_cine_page.c fake_magic_lantern.c cine_menu_settings.c cine_memory.c cine_testkit_log.c cine_crc.c
// FROM: cine_waveform.c cine_waveform_driver.c cine_waveform_layer_driver.c cine_waveform_program.c cine_waveform_open_driver.c cine_waveform_plan.c cine_scale.c cine_trace.c
// FROM: cine_drawn.c cine_cie.c cine_false_color.c cine_level_ranges_driver.c cine_markers.c cine_markers_plan.c
#include "fake_cine_page.h"

using testing::Combine;
using testing::IsNull;
using testing::NotNull;
using testing::Values;
using testing::WithParamInterface;

constexpr char FRAMES[] = "Frames and Masks";
static const char *const USER_MARKERS[MARKER_USERS] = {"User Marker 1", "User Marker 2", "User Marker 3"};

// ---- what is passed on ----

TEST_F(CinePage, PassesNoMarkerOnBeforeOneHasAColor)
{
    tick();

    EXPECT_THAT(ml_wants.markers, IsNull());
}

struct Marker {
    const char *name;
    const char *below, *row;
    uint32_t place;
};

class CommonMarker : public CinePage, public WithParamInterface<Marker> {
protected:
    CommonMarker() { color() = MARKER_WHITE; }
    static int &color() { return row(GetParam().row, GetParam().below); }
};

INSTANTIATE_TEST_SUITE_P(Is, CommonMarker, Values(
    Marker{"Center", "Center Marker", "Center Color", MARKERS_CENTER},
    Marker{"Horizontal", "Markers", "Horizontal Marker", MARKERS_HORIZONTAL},
    Marker{"Vertical", "Markers", "Vertical Marker", MARKERS_VERTICAL},
    Marker{"Grid", "Markers", "Grid Marker", MARKERS_GRID}, Marker{"Aspect", FRAMES, "Aspect Marker", MARKERS_ASPECT},
    Marker{"SafeArea", FRAMES, "Safe Area Marker", MARKERS_SAFE}), CaseName{});

TEST_P(CommonMarker, PassedOnWithItsColor)
{
    tick();

    ASSERT_THAT(ml_wants.markers, NotNull());
    EXPECT_EQ(ml_wants.markers->common[GetParam().place], MARKER_WHITE);
}

TEST_P(CommonMarker, NotPassedOnWhenItIsOffAgain)
{
    tick();
    color() = MARKER_OFF;

    tick();

    EXPECT_THAT(ml_wants.markers, IsNull());
}

TEST_P(CommonMarker, NotPassedOnWhileAllAreSwitchedOff)
{
    row("Markers: Show on") = 0;

    tick();

    EXPECT_THAT(ml_wants.markers, IsNull());
}

static std::string number_of_marker(const testing::TestParamInfo<uint32_t> &info)
{
    return std::to_string(info.param + 1);
}

class UserMarker : public CinePage, public WithParamInterface<uint32_t> {
protected:
    static const char *page() { return USER_MARKERS[GetParam()]; }
    static int &value(const char *name) { return row(name, page()); }
    static std::string its(const char *name) { return says(name, page()); }
};

INSTANTIATE_TEST_SUITE_P(Number, UserMarker, Values(0u, 1u, 2u), number_of_marker);

TEST_P(UserMarker, IsPassedOnWithItsColorAndSize)
{
    value("Color") = MARKER_WHITE;
    value("Width") = 500;

    tick();

    ASSERT_THAT(ml_wants.markers, NotNull());
    EXPECT_EQ(ml_wants.markers->user[GetParam()][MARKER_COLOUR], MARKER_WHITE);
    EXPECT_EQ(ml_wants.markers->user[GetParam()][MARKER_WIDTH], 500);
}

TEST_P(UserMarker, IsNotPassedOnWhenItIsOffAgain)
{
    value("Color") = MARKER_WHITE;
    tick();
    value("Color") = MARKER_OFF;

    tick();

    EXPECT_THAT(ml_wants.markers, IsNull());
}

// ---- the row "Markers: Show on" ----

class RowOfAllMarkers : public CinePage {
protected:
    RowOfAllMarkers() { row("Center Color") = MARKER_WHITE; }
    static ml_look row_with(uint32_t status)
    {
        ml_wants.markers_status = status;
        return look("Markers: Show on");
    }
};

TEST_F(RowOfAllMarkers, SaysThatNoMarkerHasAColor)
{
    row("Center Color") = MARKER_OFF;

    EXPECT_STREQ(row_with(CINE_FINE).warning, "No marker has a color yet.");
}

TEST_F(RowOfAllMarkers, SaysNothingWhenTheyAreThere)
{
    EXPECT_EQ(row_with(CINE_FINE).level, SAYS_NOTHING);
}

TEST_F(RowOfAllMarkers, SaysWhenTheyCome)
{
    const ml_look row = row_with(CINE_NEXT_LIVE_VIEW);

    EXPECT_STREQ(row.warning, cine_reason_text(CINE_NEXT_LIVE_VIEW));
    EXPECT_EQ(row.level, SAYS_WHEN);
}

TEST_F(RowOfAllMarkers, SaysWhyTheyCannotCome)
{
    const ml_look row = row_with(CINE_NO_PATCH);

    EXPECT_STREQ(row.warning, cine_reason_text(CINE_NO_PATCH));
    EXPECT_EQ(row.level, SAYS_NO_EFFECT);
}

TEST_F(RowOfAllMarkers, SaysNothingWhenTheyAreOff)
{
    row("Markers: Show on") = 0;

    EXPECT_EQ(row_with(CINE_NO_PATCH).level, SAYS_NOTHING);
}

// ---- center, frames and masks ----

TEST_F(CinePage, CenterTypeNeedsAColor)
{
    EXPECT_EQ(says("Center Type"), "Set Center Marker to a color first.");
}

TEST_F(CinePage, CenterTypeCountsWithAColor)
{
    row("Center Color") = MARKER_WHITE;

    EXPECT_EQ(says("Center Type"), "");
}

struct Frame {
    const char *name;
    const char *row;
    const char *says;
};

class RowOfFrames : public CinePage, public WithParamInterface<Frame> {
protected:
    static std::string says_the_row() { return says(GetParam().row, FRAMES); }
};

INSTANTIATE_TEST_SUITE_P(For, RowOfFrames, Values(
    Frame{"Ratio", "Marker Aspect Ratio", "Set Aspect Marker first."},
    Frame{"SafeAreaPercent", "Marker Safe Area %", "Set Safe Area Marker first."},
    Frame{"SafeAreaBasis", "Basis for Safe Area", "Needs a Safe Area Marker and an Aspect Marker."},
    Frame{"CustomWidth", "Custom Ratio W", "Needs Marker Aspect Ratio: Custom."},
    Frame{"CustomHeight", "Custom Ratio H", "Needs Marker Aspect Ratio: Custom."}), CaseName{});

TEST_P(RowOfFrames, SaysWhatItNeeds)
{
    EXPECT_EQ(says_the_row(), GetParam().says);
}

TEST_P(RowOfFrames, SaysNothingWhenAllIsThere)
{
    choose({{"Aspect Marker", MARKER_WHITE}, {"Safe Area Marker", MARKER_WHITE}, {"Marker Aspect Ratio", MARKER_CUSTOM}},
        FRAMES);

    EXPECT_EQ(says_the_row(), "");
}

TEST_F(CinePage, CustomRatioIsShownWithTwoDecimals)
{
    row("Custom Ratio H", FRAMES) = 205;

    EXPECT_STREQ(look("Custom Ratio H", FRAMES).value, "2.05");
}

// Canon has no color for the masks of 75% and 25%. Ours stand in two places of Canon's list that somebody else can take.
class Mask : public CinePage {
protected:
    Mask()
    {
        choose({{"Aspect Marker", MARKER_MASK_75}, {"Safe Area Marker", MARKER_MASK_25}}, FRAMES);
        cine_markers.masks = PLACE_IS_TAKEN;
    }
    static constexpr uint32_t NOT_KNOWN_YET = 0, PLACE_IS_OURS = 1, PLACE_IS_TAKEN = 2;
};

constexpr char SHOWN_AS_HALF[] = "Canon uses the place of this shade: 50% is shown.";

TEST_F(Mask, SaysThatAnotherShadeIsShown)
{
    EXPECT_EQ(says("Aspect Marker", FRAMES), SHOWN_AS_HALF);
    EXPECT_EQ(says("Safe Area Marker", FRAMES), SHOWN_AS_HALF);
}

TEST_F(Mask, SaysNothingWithTheShadeThatCanonHas)
{
    row("Aspect Marker", FRAMES) = MARKER_MASK_50;

    EXPECT_EQ(says("Aspect Marker", FRAMES), "");
}

TEST_F(Mask, SaysNothingBeforeThePlaceIsKnown)
{
    cine_markers.masks = NOT_KNOWN_YET;

    EXPECT_EQ(says("Aspect Marker", FRAMES), "");
    EXPECT_EQ(says("Safe Area Marker", FRAMES), "");
}

TEST_F(Mask, SaysNothingWhenThePlaceIsOurs)
{
    cine_markers.masks = PLACE_IS_OURS;

    EXPECT_EQ(says("Aspect Marker", FRAMES), "");
    EXPECT_EQ(says("Safe Area Marker", FRAMES), "");
}

// ---- the frames of the user ----

struct UserRow {
    const char *name;
    std::map<std::string, int> chosen;
    const char *row;
    const char *says;
};

static void PrintTo(const UserRow &row, std::ostream *out) { *out << row.name; }

class RowOfAUserMarker : public CinePage, public WithParamInterface<std::tuple<uint32_t, UserRow>> {};

static std::string number_and_row(const testing::TestParamInfo<std::tuple<uint32_t, UserRow>> &info)
{
    const auto &[number, row] = info.param;
    return std::string(row.name) + "OfNumber" + std::to_string(number + 1);
}

static const std::map<std::string, int> in_pixels = {{"Size by", MARKER_PIXEL}, {"Aspect Ratio", MARKER_CUSTOM}};
static const std::map<std::string, int> by_ratio = {{"Size by", MARKER_AREA_RATIO}, {"Aspect Ratio", MARKER_CUSTOM}};
static const std::map<std::string, int> by_ratio_239 = {{"Size by", MARKER_AREA_RATIO}, {"Aspect Ratio", MARKER_239}};
static const std::map<std::string, int> magnified = {{"Size by", MARKER_AREA_MAGNIFIED}};
static const std::map<std::string, int> from_center = {{"Position by", MARKER_CENTER}};
static const std::map<std::string, int> from_corner = {{"Position by", MARKER_UPPER_LEFT}};
static const auto EACH_USER_MARKER = Values(0u, 1u, 2u);

INSTANTIATE_TEST_SUITE_P(Size, RowOfAUserMarker, Combine(EACH_USER_MARKER, Values(
    UserRow{"WidthInPixels", in_pixels, "Width", ""}, UserRow{"HeightInPixels", in_pixels, "Height", ""},
    UserRow{"WidthByRatio", by_ratio, "Width", "Needs Size by: Pixel."},
    UserRow{"MagnificationInPixels", in_pixels, "Magnification", "Needs Size by: Ref. Area & Magn. Ratio."},
    UserRow{"MagnificationOfAnArea", magnified, "Magnification", ""},
    UserRow{"AreaInPixels", in_pixels, "Reference Area", "Needs Size by: a Ref. Area."},
    UserRow{"AreaByRatio", by_ratio, "Reference Area", ""})), number_and_row);
INSTANTIATE_TEST_SUITE_P(Ratio, RowOfAUserMarker, Combine(EACH_USER_MARKER, Values(
    UserRow{"RatioInPixels", in_pixels, "Aspect Ratio", "Needs Size by: Ref. Area & Aspect Ratio."},
    UserRow{"RatioOfAMagnifiedArea", magnified, "Aspect Ratio", "Needs Size by: Ref. Area & Aspect Ratio."},
    UserRow{"RatioByRatio", by_ratio, "Aspect Ratio", ""},
    UserRow{"CustomRatioInPixels", in_pixels, "Custom Ratio W", "Needs Aspect Ratio: Custom."},
    UserRow{"CustomRatioWithAnotherRatio", by_ratio_239, "Custom Ratio H", "Needs Aspect Ratio: Custom."},
    UserRow{"CustomRatioByRatio", by_ratio, "Custom Ratio H", ""})), number_and_row);
INSTANTIATE_TEST_SUITE_P(Place, RowOfAUserMarker, Combine(EACH_USER_MARKER, Values(
    UserRow{"HorizontalFromTheCenter", from_center, "Horizontal", ""},
    UserRow{"LeftEdgeFromTheCenter", from_center, "Left Edge", "Needs Position by: Upper-left Coordinates."},
    UserRow{"VerticalFromTheCorner", from_corner, "Vertical", "Needs Position by: Center Coordinates."},
    UserRow{"UpperEdgeFromTheCorner", from_corner, "Upper Edge", ""})), number_and_row);

TEST_P(RowOfAUserMarker, SaysWhetherItCounts)
{
    const auto &[number, its] = GetParam();
    choose(its.chosen, USER_MARKERS[number]);

    EXPECT_EQ(says(its.row, USER_MARKERS[number]), its.says);
}

// Sizes are even, so that a frame has a middle. Behind the end the other end comes.
struct Step {
    const char *name;
    const char *row;
    int from, delta, to;
};

static void PrintTo(const Step &step, std::ostream *out) { *out << step.name; }

class StepOfASize : public CinePage, public WithParamInterface<std::tuple<uint32_t, Step>> {};

static std::string number_and_step(const testing::TestParamInfo<std::tuple<uint32_t, Step>> &info)
{
    const auto &[number, step] = info.param;
    return std::string(step.name) + "OfNumber" + std::to_string(number + 1);
}

INSTANTIATE_TEST_SUITE_P(Of, StepOfASize, Combine(EACH_USER_MARKER, Values(
    Step{"OddWidthUp", "Width", 101, 1, 102}, Step{"WidthDown", "Width", 102, -1, 100},
    Step{"WidestUp", "Width", 2048, 1, 2}, Step{"HeightDown", "Height", 1080, -1, 1078},
    Step{"LowestDown", "Height", 2, -1, 1080})), number_and_step);

TEST_P(StepOfASize, GoesToTheNextEvenNumber)
{
    const auto &[number, step] = GetParam();
    row(step.row, USER_MARKERS[number]) = step.from;

    page_row_press(USER_MARKERS[number], step.row, step.delta);

    EXPECT_EQ(row(step.row, USER_MARKERS[number]), step.to);
}
