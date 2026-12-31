// When the markers stand over the live picture, how they reach Canon's task that draws the focus frames, and the orange
// mark for the part of the picture that a diagram counts apart. The markers as rectangles: test_cine_markers_plan.cc.
// How to run it: README.md
// FROM: cine_markers.c cine_markers_plan.c
#include <gmock/gmock.h>
#include <algorithm>
#include <array>
#include <cstring>
#include <ostream>
#include <string>
#include <vector>
#include "case_name.h"
#include "fake_camera_words.h"

extern "C" {
#include "cine_waveform.h"
#include "cine_markers.h"

// The diagram on the display, 0: none
static const struct cine_plan *displayed_diagram;
const struct cine_plan *cine_displayed_plan(void) { return displayed_diagram; }
}

// What the markers wrote into the camera's memory, address and value, the oldest first
using Write = std::pair<uint32_t, uint32_t>;
static std::vector<Write> written;

static struct cine_canon canon_that_writes_too()
{
    struct cine_canon table = canon_that_reads();
    table.write = [](uint32_t address, uint32_t value) {
        words[address] = value;
        written.emplace_back(address, value);
    };
    return table;
}
const struct cine_canon cine_canon = canon_that_writes_too();

using testing::Each;
using testing::ElementsAre;
using testing::Field;
using testing::IsEmpty;
using testing::Not;
using testing::Pair;
using testing::SizeIs;
using testing::UnorderedElementsAre;
using testing::Values;
using testing::WithParamInterface;

// Canon's record of the live picture: numbers of the words in it.
constexpr uint32_t LIVE_PATH = 0x006E0000;
constexpr uint32_t RECORD = LIVE_PATH + 0x18C;
enum RecordWord : uint32_t {
    CANVAS_WIDTH = RECORD, CANVAS_HEIGHT = RECORD + 4,
    WHOLE_WIDTH = RECORD + 0x10, WHOLE_HEIGHT = RECORD + 0x14,
    PART_WIDTH = RECORD + 0x18, PART_HEIGHT = RECORD + 0x1C,
    PART_LEFT = RECORD + 0x20, PART_TOP = RECORD + 0x24,
    DISPLAY_LEFT = RECORD + 0x28, DISPLAY_TOP = RECORD + 0x2C,
};

// Entries of Canon's palette, and two that are free until our shades for the masks stand there.
enum : uint32_t {
    WHITE = 32, GREEN = 33, BLUE = 34, HALF_BLACK = 36, YELLOW = 37, ORANGE = 38, MASK_75 = 40, MASK_25 = 41
};
constexpr uint32_t palette_word(uint32_t palette, uint32_t entry)
{
    return CINE_FRAMES_PALETTES + 0x100 * palette + 4 * entry;
}

// One object as Canon's loop reads it. A line has both ends, a rectangle its corner and its size.
enum Kind : uint32_t { HIDDEN = 0, LINE = 4, RECTANGLE = 5 };
struct Object {
    uint32_t kind;
    std::array<uint32_t, 4> place;
    std::array<uint8_t, 4> look;
};

static bool operator==(const Object &a, const Object &b)
{
    return a.kind == b.kind && a.place == b.place && a.look == b.look;
}

static void PrintTo(const Object &object, std::ostream *out)
{
    *out << (object.kind == LINE ? "line " : object.kind == RECTANGLE ? "rectangle " : "hidden ")
         << testing::PrintToString(object.place) << " look " << testing::PrintToString(object.look);
}

static Object line(std::array<uint32_t, 4> ends, uint8_t color, uint8_t thickness)
{
    return {LINE, ends, {color, thickness, 0, 0}};
}

static Object outline(std::array<uint32_t, 4> place, uint8_t color, uint8_t thickness)
{
    return {RECTANGLE, place, {1, 0, color, thickness}};
}

static uint32_t color_of(const Object &object) { return object.kind == LINE ? object.look[0] : object.look[2]; }
static uint32_t fill_of(const Object &object) { return object.look[1]; }

// A movie in live view on the rear screen, 1280 x 720 points of 1280 x 960. The user has a red line through its middle.
class Markers : public testing::Test {
protected:
    cine_camera camera = {.movie = 1, .live = 1, .idle = 1};
    cine_marker_settings settings;
    int *const common = settings.common;

    void SetUp() override
    {
        words[CINE_LIVE_PATH] = LIVE_PATH;
        words[CINE_FRAMES_SHOWN] = 1;
        show_movie();
        take_all_markers_away();
        common[MARKERS_HORIZONTAL] = MARKER_RED;
    }

    void take_all_markers_away()
    {
        for (uint32_t i = 0; i < MARKERS_COMMON; i++)
            common[i] = cine_markers_plan_limits(MARKER_USERS, i).start;
        for (uint32_t user = 0; user < MARKER_USERS; user++)
            for (uint32_t i = 0; i < MARKER_SETTINGS; i++)
                settings.user[user][i] = cine_markers_plan_limits(user, i).start;
    }

    // whole: all that the live view shows. part: what is recorded of it.
    static void show_picture(uint32_t canvas_w, uint32_t canvas_h, uint32_t whole_w, uint32_t whole_h, uint32_t part_w,
                             uint32_t part_h)
    {
        words[CINE_FRAMES_CANVAS] = words[CANVAS_WIDTH] = canvas_w;
        words[CINE_FRAMES_CANVAS + 4] = words[CANVAS_HEIGHT] = canvas_h;
        words[WHOLE_WIDTH] = whole_w;
        words[WHOLE_HEIGHT] = whole_h;
        words[PART_WIDTH] = part_w;
        words[PART_HEIGHT] = part_h;
        words[PART_LEFT] = (whole_w - part_w) / 2;
        words[PART_TOP] = (whole_h - part_h) / 2;
        words[DISPLAY_LEFT] = (canvas_w - part_w) / 2;
        words[DISPLAY_TOP] = (canvas_h - part_h) / 2;
    }
    static void show_movie() { show_picture(1280, 960, 1280, 720, 1280, 720); }

    void show_photo(uint32_t part_w = 960, uint32_t part_h = 640)
    {
        camera.movie = 0;
        show_picture(960, 640, 960, 640, part_w, part_h);
    }

    void pass_time(int ms)
    {
        for (; ms > 0; ms -= 20)
            cine_markers_tick(&camera, &settings);
    }
    // What two looks in a row give counts, and one more makes sure of it.
    void look() { pass_time(60); }

    // What Canon's loop gets in front of its own ten objects.
    static std::vector<Object> drawn()
    {
        uint32_t list[2] = {CINE_FRAMES_OBJECTS, 10};
        cine_markers_list_replace(list);
        std::vector<Object> objects(list[1] - 10);
        for (size_t i = 0; i < objects.size(); i++)
            objects[i] = object_at(list[0] + 12 * i);
        return objects;
    }

    static int requests()
    {
        return std::count(written.begin(), written.end(), Write(CINE_FRAMES_REQUEST, 1));
    }

private:
    static Object object_at(uint32_t address)
    {
        const auto *object_words = reinterpret_cast<const uint32_t *>(uintptr_t{address});  // kind, item, visible
        const auto *item = reinterpret_cast<const uint8_t *>(uintptr_t{object_words[1]});
        Object object = {object_words[2] ? object_words[0] : HIDDEN, {}, {}};
        memcpy(object.place.data(), item, sizeof(object.place));
        memcpy(object.look.data(), item + sizeof(object.place), sizeof(object.look));
        return object;
    }
};

TEST_F(Markers, MarkerStandsOnTheLivePicture)
{
    look();

    EXPECT_THAT(drawn(), ElementsAre(line({0, 478, 1279, 478}, ORANGE, 4)));
    EXPECT_EQ(cine_markers.why, MARKERS_SEEN);
}

TEST_F(Markers, OneLookIsNotEnough)
{
    pass_time(20);

    EXPECT_THAT(drawn(), IsEmpty());
}

TEST_F(Markers, UprightLineIsDrawnFromTopToBottom)
{
    common[MARKERS_HORIZONTAL] = MARKER_OFF;
    common[MARKERS_VERTICAL] = MARKER_GREEN;

    look();

    EXPECT_THAT(drawn(), ElementsAre(line({638, 120, 638, 839}, GREEN, 4)));
}

// ---- which markers the user wants ----

TEST_F(Markers, WithoutAColorThereIsNone)
{
    common[MARKERS_HORIZONTAL] = MARKER_OFF;

    look();

    EXPECT_THAT(drawn(), IsEmpty());
    EXPECT_EQ(cine_markers.why, MARKERS_NONE);
}

TEST_F(Markers, SwitchTakesAllAway)
{
    look();
    common[MARKERS_SHOW] = 0;

    look();

    EXPECT_THAT(drawn(), IsEmpty());
    EXPECT_EQ(cine_markers.why, MARKERS_NOT_WANTED);
}

TEST_F(Markers, SwitchBringsThemBack)
{
    common[MARKERS_SHOW] = 0;
    look();
    common[MARKERS_SHOW] = 3;

    look();

    EXPECT_THAT(drawn(), SizeIs(1));
}

TEST_F(Markers, MarkersOnlyForTheViewfinderAreNotOnTheRearScreen)
{
    common[MARKERS_SHOW] = 2;

    look();

    EXPECT_THAT(drawn(), IsEmpty());
    EXPECT_EQ(cine_markers.why, MARKERS_OTHER_DISPLAY);
}

struct Single {
    const char *name;
    uint32_t setting;
    size_t objects;
};

class SingleMarker : public Markers, public WithParamInterface<Single> {};

INSTANTIATE_TEST_SUITE_P(Of, SingleMarker, Values(
    Single{"Center", MARKERS_CENTER, 2}, Single{"Horizontal", MARKERS_HORIZONTAL, 1},
    Single{"Vertical", MARKERS_VERTICAL, 1}, Single{"Grid", MARKERS_GRID, 4},
    Single{"Aspect", MARKERS_ASPECT, 2}, Single{"SafeArea", MARKERS_SAFE, 4}),
    CaseName{});

TEST_P(SingleMarker, IsDrawnWithoutAnyOther)
{
    common[MARKERS_HORIZONTAL] = MARKER_OFF;
    common[GetParam().setting] = MARKER_RED;

    look();

    EXPECT_THAT(drawn(), SizeIs(GetParam().objects));
}

class SingleUserFrame : public Markers, public WithParamInterface<uint32_t> {};

INSTANTIATE_TEST_SUITE_P(Number, SingleUserFrame, Values(0u, 1u, 2u),
    [](const auto &info) { return std::to_string(info.param + 1); });

TEST_P(SingleUserFrame, IsDrawnWithoutAnyOther)
{
    common[MARKERS_HORIZONTAL] = MARKER_OFF;
    settings.user[GetParam()][MARKER_COLOUR] = MARKER_RED;

    look();

    EXPECT_THAT(drawn(), SizeIs(4));
}

// ---- where the live picture is ----

// One word of the camera is wrong for six seconds, and then right again.
struct WrongWord {
    const char *name;
    uint32_t address, value;
    uint32_t why;
};

class WrongWordInMovie : public Markers, public WithParamInterface<WrongWord> {};

INSTANTIATE_TEST_SUITE_P(Of, WrongWordInMovie, Values(
    WrongWord{"OtherDisplayInUse", CINE_OUTPUT, 1, MARKERS_OTHER_DISPLAY},
    WrongWord{"NoLivePath", CINE_LIVE_PATH, 0, MARKERS_NO_PICTURE},
    WrongWord{"LivePathAtAnOddPlace", CINE_LIVE_PATH, LIVE_PATH + 2, MARKERS_NO_PICTURE},
    WrongWord{"LivePathAtTheEndOfTheMemory", CINE_LIVE_PATH, 0x7FFFFFF0, MARKERS_NO_PICTURE},
    WrongWord{"RecordOfANarrowerDisplay", CANVAS_WIDTH, 1279, MARKERS_NO_PICTURE},
    WrongWord{"RecordOfALowerDisplay", CANVAS_HEIGHT, 959, MARKERS_NO_PICTURE},
    WrongWord{"LayerOfAnotherDisplay", CINE_FRAMES_CANVAS, 900, MARKERS_NO_PICTURE},
    WrongWord{"NoHeight", PART_HEIGHT, 0, MARKERS_NO_PICTURE},
    WrongWord{"WiderThanTheDisplay", PART_WIDTH, 1281, MARKERS_NO_PICTURE},
    WrongWord{"HigherThanTheDisplay", PART_HEIGHT, 961, MARKERS_NO_PICTURE},
    WrongWord{"BeyondTheRightEdge", DISPLAY_LEFT, 1, MARKERS_NO_PICTURE},
    WrongWord{"BeyondTheLowerEdge", DISPLAY_TOP, 241, MARKERS_NO_PICTURE},
    WrongWord{"FourToThree", PART_WIDTH, 960, MARKERS_NO_PICTURE},
    WrongWord{"WiderThanTwoToOne", PART_HEIGHT, 600, MARKERS_NO_PICTURE}), CaseName{});

TEST_P(WrongWordInMovie, HidesTheMarkersAsLongAsItIsThere)
{
    look();
    words[GetParam().address] = GetParam().value;

    pass_time(6000);

    EXPECT_THAT(drawn(), IsEmpty());
    EXPECT_EQ(cine_markers.why, GetParam().why);
}

TEST_P(WrongWordInMovie, LetsThemComeBackWhenItIsRightAgain)
{
    const uint32_t right = words[GetParam().address];
    words[GetParam().address] = GetParam().value;
    pass_time(6000);
    words[GetParam().address] = right;

    look();

    EXPECT_THAT(drawn(), SizeIs(1));
    EXPECT_EQ(cine_markers.why, MARKERS_SEEN);
}

TEST_F(Markers, DisplayWiderThanAnyIsNotBelieved)
{
    show_picture(2049, 960, 1280, 720, 1280, 720);

    look();

    EXPECT_THAT(drawn(), IsEmpty());
    EXPECT_EQ(cine_markers.why, MARKERS_NO_PICTURE);
}

TEST_F(Markers, DisplayHigherThanAnyIsNotBelieved)
{
    show_picture(1280, 2049, 1280, 720, 1280, 720);

    look();

    EXPECT_THAT(drawn(), IsEmpty());
    EXPECT_EQ(cine_markers.why, MARKERS_NO_PICTURE);
}

// Canon's record says nothing then, whatever stands in it.
TEST_F(Markers, NoMarkerWithoutLiveView)
{
    camera.live = 0;

    look();

    EXPECT_THAT(drawn(), IsEmpty());
    EXPECT_EQ(cine_markers.why, MARKERS_NO_PICTURE);
}

TEST_F(Markers, NoMarkerWhileSomethingCoversTheLivePicture)
{
    camera.idle = 0;

    look();

    EXPECT_THAT(drawn(), IsEmpty());
    EXPECT_EQ(cine_markers.why, MARKERS_NO_PICTURE);
}

// ---- photos ----

TEST_F(Markers, RecordOfTheMovieDoesNotCountForAPhoto)
{
    camera.movie = 0;

    look();

    EXPECT_THAT(drawn(), IsEmpty());
    EXPECT_EQ(cine_markers.why, MARKERS_NO_PICTURE);
}

struct PhotoShape {
    const char *name;
    uint32_t width, height;
};

class PhotoWithMarkers : public Markers, public WithParamInterface<PhotoShape> {};

INSTANTIATE_TEST_SUITE_P(Of, PhotoWithMarkers, Values(
    PhotoShape{"ThreeToTwo", 960, 640}, PhotoShape{"SixteenToNine", 960, 540},
    PhotoShape{"FourToThree", 853, 640}, PhotoShape{"OneToOne", 640, 640},
    PhotoShape{"ThreeToTwoTwoPercentNarrower", 294, 200}, PhotoShape{"ThreeToTwoTwoPercentWider", 306, 200},
    PhotoShape{"SixteenToNineTwoPercentNarrower", 392, 225}, PhotoShape{"SixteenToNineTwoPercentWider", 408, 225},
    PhotoShape{"FourToThreeTwoPercentNarrower", 392, 300}, PhotoShape{"FourToThreeTwoPercentWider", 408, 300},
    PhotoShape{"OneToOneTwoPercentNarrower", 392, 400}, PhotoShape{"OneToOneTwoPercentWider", 408, 400}), CaseName{});

TEST_P(PhotoWithMarkers, HasThem)
{
    show_photo(GetParam().width, GetParam().height);

    look();

    EXPECT_THAT(drawn(), SizeIs(1));
}

class PictureThatIsNoPhoto : public Markers, public WithParamInterface<PhotoShape> {};

INSTANTIATE_TEST_SUITE_P(Of, PictureThatIsNoPhoto, Values(
    PhotoShape{"TwoToOne", 960, 480},
    PhotoShape{"ThreeToTwoTooNarrow", 293, 200}, PhotoShape{"ThreeToTwoTooWide", 307, 200},
    PhotoShape{"SixteenToNineTooNarrow", 391, 225}, PhotoShape{"SixteenToNineTooWide", 409, 225},
    PhotoShape{"FourToThreeTooNarrow", 391, 300}, PhotoShape{"FourToThreeTooWide", 409, 300},
    PhotoShape{"OneToOneTooNarrow", 391, 400}, PhotoShape{"OneToOneTooWide", 409, 400}), CaseName{});

TEST_P(PictureThatIsNoPhoto, HasNoMarkers)
{
    show_photo(GetParam().width, GetParam().height);

    look();

    EXPECT_THAT(drawn(), IsEmpty());
}

class WrongWordInPhoto : public Markers, public WithParamInterface<WrongWord> {};

INSTANTIATE_TEST_SUITE_P(Of, WrongWordInPhoto, Values(
    WrongWord{"Magnified", CINE_MAGNIFY_1, 1, MARKERS_MAGNIFIED},
    WrongWord{"MagnifiedInTheOtherWord", CINE_MAGNIFY_2, 1, MARKERS_MAGNIFIED},
    WrongWord{"WholeWiderThanTheDisplay", WHOLE_WIDTH, 961, MARKERS_NO_PICTURE},
    WrongWord{"WholeHigherThanTheDisplay", WHOLE_HEIGHT, 641, MARKERS_NO_PICTURE},
    WrongWord{"WholeIsNotThreeToTwo", WHOLE_HEIGHT, 540, MARKERS_NO_PICTURE},
    WrongWord{"PartBeyondTheRightEdge", PART_LEFT, 1, MARKERS_NO_PICTURE},
    WrongWord{"PartBeyondTheLowerEdge", PART_TOP, 101, MARKERS_NO_PICTURE}), CaseName{});

TEST_P(WrongWordInPhoto, HidesTheMarkersAsLongAsItIsThere)
{
    show_photo(960, 540);
    look();
    words[GetParam().address] = GetParam().value;

    pass_time(6000);

    EXPECT_THAT(drawn(), IsEmpty());
    EXPECT_EQ(cine_markers.why, GetParam().why);
}

TEST_P(WrongWordInPhoto, LetsThemComeBackWhenItIsRightAgain)
{
    show_photo(960, 540);
    const uint32_t right = words[GetParam().address];
    words[GetParam().address] = GetParam().value;
    pass_time(6000);
    words[GetParam().address] = right;

    look();

    EXPECT_THAT(drawn(), SizeIs(1));
    EXPECT_EQ(cine_markers.why, MARKERS_SEEN);
}

// A few points smaller than the display, as Canon rounds it. The next two tests change one number of this photo.
TEST_F(Markers, PhotoWithASmallBorderHasThem)
{
    show_photo();
    show_picture(960, 640, 948, 632, 948, 632);

    look();

    EXPECT_THAT(drawn(), SizeIs(1));
}

TEST_F(Markers, PartWiderThanTheWholePhotoIsNotBelieved)
{
    show_photo();
    show_picture(960, 640, 948, 632, 948, 632);
    words[PART_WIDTH] = 950;

    look();

    EXPECT_THAT(drawn(), IsEmpty());
}

TEST_F(Markers, PartHigherThanTheWholePhotoIsNotBelieved)
{
    show_photo();
    show_picture(960, 640, 948, 632, 948, 632);
    words[PART_HEIGHT] = 634;

    look();

    EXPECT_THAT(drawn(), IsEmpty());
}

// Its record is that of the part that is shown.
TEST_F(Markers, MagnifiedMovieKeepsItsMarkers)
{
    words[CINE_MAGNIFY_1] = 1;

    look();

    EXPECT_THAT(drawn(), SizeIs(1));
}

// ---- Canon draws the layer when it is asked ----

TEST_F(Markers, HiddenLayerIsNotAskedFor)
{
    words[CINE_FRAMES_SHOWN] = 0;

    pass_time(40000);

    EXPECT_EQ(requests(), 0);
}

// A drawing that is running clears a request at its end.
TEST_F(Markers, CanonIsAskedTenTimesInCaseARequestIsLost)
{
    pass_time(2000);

    EXPECT_EQ(requests(), 10);
}

TEST_F(Markers, LaterCanonIsAskedEveryFiveSeconds)
{
    pass_time(2000);
    written.clear();

    pass_time(50000);

    EXPECT_EQ(requests(), 10);
}

TEST_F(Markers, NobodyAsksWhenTheLastMarkerIsGoneFromTheLayer)
{
    look();
    drawn();
    common[MARKERS_HORIZONTAL] = MARKER_OFF;
    look();
    drawn();
    written.clear();

    pass_time(60000);

    EXPECT_EQ(requests(), 0);
}

TEST_F(Markers, CanonsOwnFramesFollowUnchangedSoTheyLieOnTop)
{
    words[CINE_FRAMES_OBJECTS] = 5;
    words[CINE_FRAMES_OBJECTS + 9 * 12 + 8] = 1;
    look();
    uint32_t list[2] = {CINE_FRAMES_OBJECTS, 10};

    cine_markers_list_replace(list);

    ASSERT_EQ(list[1], 11u);
    const auto *objects = reinterpret_cast<const uint32_t *>(uintptr_t{list[0]});
    EXPECT_EQ(objects[3], 5u);
    EXPECT_EQ(objects[3 + 9 * 3 + 2], 1u);
}

TEST_F(Markers, AnotherListOfCanonsStaysAsItIs)
{
    look();
    uint32_t list[2] = {CINE_FRAMES_OBJECTS + 4, 10};

    cine_markers_list_replace(list);

    EXPECT_THAT(list, ElementsAre(CINE_FRAMES_OBJECTS + 4, 10));
}

TEST_F(Markers, ListWithAnotherNumberOfFramesStaysAsItIs)
{
    look();
    uint32_t list[2] = {CINE_FRAMES_OBJECTS, 9};

    cine_markers_list_replace(list);

    EXPECT_THAT(list, ElementsAre(CINE_FRAMES_OBJECTS, 9));
}

// The display can change between our look and Canon's drawing.
class DisplayChanges : public Markers, public WithParamInterface<WrongWord> {};

INSTANTIATE_TEST_SUITE_P(In, DisplayChanges, Values(
    WrongWord{"Width", CINE_FRAMES_CANVAS, 900, 0}, WrongWord{"Height", CINE_FRAMES_CANVAS + 4, 600, 0}), CaseName{});

TEST_P(DisplayChanges, MarkersForTheOtherOneAreNotDrawn)
{
    look();

    words[GetParam().address] = GetParam().value;

    EXPECT_THAT(drawn(), IsEmpty());
}

TEST_P(DisplayChanges, MarkersAreThereAgainWithTheFirstOne)
{
    look();
    const uint32_t right = words[GetParam().address];
    words[GetParam().address] = GetParam().value;
    drawn();

    words[GetParam().address] = right;

    EXPECT_THAT(drawn(), SizeIs(1));
}

// ---- two shades of black for the masks, in all four palettes of Canon ----

class MaskShades : public Markers {
protected:
    void SetUp() override
    {
        Markers::SetUp();
        words[CINE_FRAMES_SHOWN] = 0;  // no requests between the writes that count here
    }

    static std::vector<uint32_t> fills()
    {
        std::vector<uint32_t> list;
        for (const Object &object : drawn())
            list.push_back(fill_of(object));
        return list;
    }
};

TEST_F(MaskShades, AreWrittenIntoAllPalettesBeforeAnyMaskIsChosen)
{
    pass_time(20);

    EXPECT_THAT(written, UnorderedElementsAre(
        Pair(palette_word(0, MASK_75), 0xC0), Pair(palette_word(0, MASK_25), 0x40),
        Pair(palette_word(1, MASK_75), 0xC0), Pair(palette_word(1, MASK_25), 0x40),
        Pair(palette_word(2, MASK_75), 0xC0), Pair(palette_word(2, MASK_25), 0x40),
        Pair(palette_word(3, MASK_75), 0xC0), Pair(palette_word(3, MASK_25), 0x40)));
}

// The page warns when they are not there.
TEST_F(MaskShades, AreReportedAsWritten)
{
    pass_time(20);

    EXPECT_EQ(cine_markers.masks, 1u);
}

struct Mask {
    const char *name;
    int choice;
    uint32_t entry;
};

class MaskColor : public MaskShades, public WithParamInterface<Mask> {
protected:
    void SetUp() override
    {
        MaskShades::SetUp();
        common[MARKERS_HORIZONTAL] = MARKER_OFF;
        common[MARKERS_ASPECT] = GetParam().choice;
    }
};

INSTANTIATE_TEST_SUITE_P(Percent, MaskColor, Values(
    Mask{"Hundred", MARKER_MASK_100, 35}, Mask{"SeventyFive", MARKER_MASK_75, MASK_75},
    Mask{"Fifty", MARKER_MASK_50, HALF_BLACK}, Mask{"TwentyFive", MARKER_MASK_25, MASK_25}),
    CaseName{});

TEST_P(MaskColor, FillsAnAreaAboveAndBelowThePicture)
{
    look();

    EXPECT_THAT(fills(), ElementsAre(GetParam().entry, GetParam().entry));
    EXPECT_THAT(drawn(), Each(Field(&Object::kind, RECTANGLE)));
}

// Somebody else has one of the eight places.
class TakenShade : public MaskShades {
protected:
    void SetUp() override
    {
        MaskShades::SetUp();
        words[palette_word(2, MASK_75)] = 7;
        common[MARKERS_HORIZONTAL] = MARKER_OFF;
        common[MARKERS_ASPECT] = MARKER_MASK_25;
        common[MARKERS_SAFE] = MARKER_MASK_75;
    }
};

TEST_F(TakenShade, LeavesEveryPaletteAsItIs)
{
    pass_time(40000);

    EXPECT_THAT(written, IsEmpty());
}

TEST_F(TakenShade, IsReportedAsTaken)
{
    pass_time(20);

    EXPECT_EQ(cine_markers.masks, 2u);
}

TEST_F(TakenShade, IsReportedAsWrittenAfterItIsFree)
{
    look();
    words[palette_word(2, MASK_75)] = 0;

    pass_time(6000);

    EXPECT_EQ(cine_markers.masks, 1u);
}

TEST_F(TakenShade, ShowsBothMasksInCanonsHalfBlack)
{
    look();

    EXPECT_THAT(fills(), ElementsAre(HALF_BLACK, HALF_BLACK, HALF_BLACK, HALF_BLACK, HALF_BLACK, HALF_BLACK));
}

TEST_F(TakenShade, BothMasksGetTheirOwnAfterItIsFree)
{
    look();
    words[palette_word(2, MASK_75)] = 0;

    pass_time(6000);

    EXPECT_THAT(fills(), ElementsAre(MASK_25, MASK_25, MASK_75, MASK_75, MASK_75, MASK_75));
    EXPECT_THAT(written, SizeIs(8));
}

// ---- the mark for the part of the picture that a diagram counts apart ----

// A waveform of one line, a quarter from the top, on the rear screen. The user has no marker.
class DiagramMark : public Markers {
protected:
    cine_plan diagram = {};

    void SetUp() override
    {
        Markers::SetUp();
        common[MARKERS_HORIZONTAL] = MARKER_OFF;
        select_line(270);
        displayed_diagram = &diagram;
    }

    void select_line(uint32_t line)
    {
        diagram.area[6] = CINE_UNIT_KIND_SELECT;
        diagram.area[3] = 1080;
        diagram.line = line;
    }

    // Columns 480 to 720 and lines 270 to 405 of the 960 x 540 that are counted.
    void choose_spot()
    {
        diagram.area[6] = 0;
        diagram.area[4] = 960;
        diagram.area[5] = 540;
        diagram.spot = 0x100;
        const uint32_t edges[4] = {480, 720, 270, 405};
        std::copy(edges, edges + 4, diagram.edges);
    }
};

TEST_F(DiagramMark, SelectLineIsMarkedWhereItIsCounted)
{
    look();

    EXPECT_THAT(drawn(), ElementsAre(line({0, 300, 1279, 300}, ORANGE, 3)));
}

TEST_F(DiagramMark, IsNoMarkerOfTheUser)
{
    look();

    EXPECT_EQ(cine_markers.mark, 1u);
    EXPECT_EQ(cine_markers.boxes, 0u);
    EXPECT_EQ(cine_markers.why, MARKERS_NONE);
}

TEST_F(DiagramMark, MovesWithTheLine)
{
    look();
    select_line(540);

    look();

    EXPECT_THAT(drawn(), ElementsAre(line({0, 480, 1279, 480}, ORANGE, 3)));
}

TEST_F(DiagramMark, SpotIsMarkedWithASquare)
{
    choose_spot();

    look();

    EXPECT_THAT(drawn(), ElementsAre(outline({640, 480, 320, 180}, ORANGE, 3)));
}

TEST_F(DiagramMark, LiesOnTopOfTheMarkersOfTheUser)
{
    common[MARKERS_HORIZONTAL] = MARKER_WHITE;

    look();

    EXPECT_THAT(drawn(), ElementsAre(line({0, 478, 1279, 478}, WHITE, 4), line({0, 300, 1279, 300}, ORANGE, 3)));
}

TEST_F(DiagramMark, StaysWhenTheMarkersAreSwitchedOff)
{
    common[MARKERS_HORIZONTAL] = MARKER_WHITE;
    common[MARKERS_SHOW] = 0;

    look();

    EXPECT_THAT(drawn(), ElementsAre(line({0, 300, 1279, 300}, ORANGE, 3)));
}

TEST_F(DiagramMark, IsNotThereForADiagramOnTheOtherDisplay)
{
    diagram.layer[CINE_LAYER_DISPLAY] = 1;

    pass_time(6000);

    EXPECT_THAT(drawn(), IsEmpty());
    EXPECT_EQ(cine_markers.mark, 0u);
}

TEST_F(DiagramMark, IsThickerInTheViewfinder)
{
    diagram.layer[CINE_LAYER_DISPLAY] = 1;
    words[CINE_DISPLAY] = 1;
    words[CINE_OUTPUT] = 1;

    look();

    EXPECT_THAT(drawn(), ElementsAre(line({0, 300, 1279, 300}, ORANGE, 4)));
}

TEST_F(DiagramMark, GoesWithTheDiagram)
{
    look();
    displayed_diagram = nullptr;

    look();

    EXPECT_THAT(drawn(), IsEmpty());
    EXPECT_EQ(cine_markers.mark, 0u);
}

TEST_F(DiagramMark, NobodyAsksCanonAfterItIsGoneFromTheLayer)
{
    look();
    drawn();
    displayed_diagram = nullptr;
    look();
    drawn();
    written.clear();

    pass_time(60000);

    EXPECT_EQ(requests(), 0);
}

TEST_F(DiagramMark, WaitsUntilTheHeightOfThePictureIsKnown)
{
    diagram.area[3] = 0;
    pass_time(6000);
    ASSERT_THAT(drawn(), IsEmpty());
    diagram.area[3] = 1080;

    look();

    EXPECT_THAT(drawn(), SizeIs(1));
}

TEST_F(DiagramMark, SquareWaitsUntilTheWidthThatIsCountedIsKnown)
{
    choose_spot();
    diagram.area[4] = 0;
    pass_time(6000);
    ASSERT_THAT(drawn(), IsEmpty());
    diagram.area[4] = 960;

    look();

    EXPECT_THAT(drawn(), SizeIs(1));
}

TEST_F(DiagramMark, SquareWaitsUntilTheHeightThatIsCountedIsKnown)
{
    choose_spot();
    diagram.area[5] = 0;
    pass_time(6000);
    ASSERT_THAT(drawn(), IsEmpty());
    diagram.area[5] = 540;

    look();

    EXPECT_THAT(drawn(), SizeIs(1));
}

TEST_F(DiagramMark, ComesBackAfterSomethingHasCoveredTheLivePicture)
{
    camera.idle = 0;
    pass_time(6000);
    ASSERT_THAT(drawn(), IsEmpty());
    camera.idle = 1;

    look();

    EXPECT_THAT(drawn(), SizeIs(1));
}

TEST_F(DiagramMark, IsOnlyForMovies)
{
    show_photo();
    look();
    ASSERT_THAT(drawn(), IsEmpty());
    camera.movie = 1;
    show_movie();

    look();

    EXPECT_THAT(drawn(), SizeIs(1));
}

// It takes the first color that no marker of the user has: orange, yellow, green, blue, white.
struct ColorsInUse {
    const char *name;
    int horizontal, vertical, grid, safe, center;
    uint32_t mark;
};

class DiagramMarkColor : public DiagramMark, public WithParamInterface<ColorsInUse> {};

INSTANTIATE_TEST_SUITE_P(UserHas, DiagramMarkColor, Values(
    ColorsInUse{"None", 0, 0, 0, 0, 0, ORANGE},
    ColorsInUse{"Red", MARKER_RED, 0, 0, 0, 0, YELLOW},
    ColorsInUse{"RedAndYellow", MARKER_RED, MARKER_YELLOW, 0, 0, 0, GREEN},
    ColorsInUse{"RedYellowAndGreen", MARKER_RED, MARKER_YELLOW, MARKER_GREEN, 0, 0, BLUE},
    ColorsInUse{"AllButGreen", MARKER_RED, MARKER_YELLOW, 0, MARKER_BLUE, MARKER_WHITE, GREEN},
    ColorsInUse{"AllButWhite", MARKER_RED, MARKER_YELLOW, MARKER_GREEN, MARKER_BLUE, 0, WHITE},
    ColorsInUse{"All", MARKER_RED, MARKER_YELLOW, MARKER_GREEN, MARKER_BLUE, MARKER_WHITE, ORANGE}),
    CaseName{});

TEST_P(DiagramMarkColor, IsTheFirstThatNoMarkerHas)
{
    common[MARKERS_HORIZONTAL] = GetParam().horizontal;
    common[MARKERS_VERTICAL] = GetParam().vertical;
    common[MARKERS_GRID] = GetParam().grid;
    common[MARKERS_SAFE] = GetParam().safe;
    common[MARKERS_CENTER] = GetParam().center;

    look();

    ASSERT_THAT(drawn(), Not(IsEmpty()));
    EXPECT_EQ(color_of(drawn().back()), GetParam().mark);
}

TEST_F(DiagramMark, IsOrangeAgainWhenTheUserTakesTheRedMarkerAway)
{
    common[MARKERS_HORIZONTAL] = MARKER_RED;
    look();
    common[MARKERS_HORIZONTAL] = MARKER_OFF;

    look();

    EXPECT_THAT(drawn(), ElementsAre(line({0, 300, 1279, 300}, ORANGE, 3)));
}
