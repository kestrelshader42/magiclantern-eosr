// The diagrams of a picture in playback, where the unit of the camera does not run: the processor copies the picture line by line and counts it.
// How to run it: README.md
// FROM: cine_playback.c cine_drawn.c cine_cie.c cine_scale.c cine_trace.c cine_waveform.c cine_waveform_driver.c cine_waveform_layer_driver.c
// FROM: cine_waveform_open_driver.c cine_waveform_plan.c cine_waveform_program.c cine_crc.c
#include <vector>

#include "case_name.h"
#include "fake_map.h"
#include "fake_still_picture.h"

extern "C" {
const struct cine_canon cine_canon = canon_with_the_unit_and_a_still_picture();
}

using testing::_;
using testing::ElementsAre;
using testing::IsEmpty;
using testing::NiceMock;
using testing::Values;
using testing::WithParamInterface;

constexpr uint32_t WAVE = CINE_CHOICE_MAKE(CINE_LINE, 0, 0, 0);
constexpr uint32_t RGB = CINE_CHOICE_MAKE(CINE_RGB, 0, 0, 0);
constexpr uint32_t YPBPR = CINE_CHOICE_MAKE(CINE_YPBPR, 0, 0, 0);
constexpr uint32_t VECTOR = CINE_CHOICE_MAKE(CINE_VECTOR, 0, 0, 0);
constexpr uint32_t HISTOGRAM = CINE_CHOICE_MAKE(CINE_HISTOGRAM, 0, 0, 0);
constexpr uint32_t CIE = CINE_CHOICE_MAKE(CINE_CIE, 0, 0, 0);
constexpr uint32_t FINDER = 1;
constexpr uint32_t SETTINGS = 0x00690000;
constexpr uint32_t PLAYER = 0x006C0000;
constexpr int SECOND = 50;  // ticks

// Each column of points is one code brighter than the one before.
static Point ramp(uint32_t x) { return {std::min(x, 1023u), 512, 512}; }
static Point ramp_after_104_black_columns(uint32_t x) { return {x < 104 ? 0 : std::min(x - 104, 1023u), 512, 512}; }
static Point ramp_from_above(uint32_t) { return {still.row, 512, 512}; }
static Point gray(uint32_t) { return {800, 512, 512}; }
static Point red(uint32_t) { return {217, 395, 1023}; }         // the red of BT.709
static Point red_of_601(uint32_t) { return {306, 339, 1023}; }  // the same red in a photo

class Playback : public testing::Test {
protected:
    NiceMock<WaveformUnit> unit;

    void SetUp() override
    {
        set_byte(CINE_REAR_READS, 1);
        set_byte(CINE_FINDER_READS, 1);
        words[CINE_MEMORY_SET] = 1;
        set_byte(CINE_MEMORY_RIGHT, 1);
        words[CINE_CANON_SETTINGS] = SETTINGS;
        playback_is_open();
        still_picture_is(1024, 680, ramp);
    }

    void ticks(int many, uint32_t choice = WAVE, uint32_t wanted = 1)
    {
        while (many--)
            cine_playback_tick(wanted, choice);
    }
    // How many ticks it takes until the diagram is seen, at most so many.
    int ticks_until_shown(uint32_t choice = WAVE, int most = 60)
    {
        for (int many = 1; many <= most; many++) {
            ticks(1, choice);
            if (is_shown())
                return many;
        }
        ADD_FAILURE() << "no diagram: " << cine_reason_text(cine_playback.why);
        return 0;
    }

    bool is_shown() const { return cine_playback.shown && unit.on_display; }
    static uint32_t why() { return cine_playback.why; }
    FakeMap seen(uint32_t cells_in_a_line = 512) { return FakeMap::copy_of(unit.memory(unit.on_display), cells_in_a_line); }

    // The lines with light in this column.
    std::vector<uint32_t> light_in(uint32_t x)
    {
        const FakeMap map = seen();
        std::vector<uint32_t> lines;
        for (uint32_t y = 0; y < 128; y++)
            if (map.count(x, y))
                lines.push_back(y);
        return lines;
    }
};

class Shown : public Playback {
protected:
    void SetUp() override
    {
        Playback::SetUp();
        ticks_until_shown();
        still.lines_copied = 0;
    }
};

// ---- the waveform ----

TEST_F(Shown, WaveformOfARampIsADiagonal)
{
    EXPECT_THAT(light_in(0), ElementsAre(127));
    EXPECT_THAT(light_in(200), ElementsAre(127 - 200 / 4));
    EXPECT_THAT(light_in(511), ElementsAre(0));
}

TEST_F(Shown, EachQuarterHasItsNumberForTheColor)
{
    EXPECT_EQ(seen().quarter(0, 3), 0u);
    EXPECT_EQ(seen().quarter(511, 3), 3u);
}

TEST_F(Shown, WaveformCanHaveItsScale)
{
    ticks_until_shown(WAVE | CINE_SCALE);

    EXPECT_GT(seen().cells_with(CINE_SECOND), 0u);
}

// Each cell has only a few points here.
TEST_F(Playback, AttackMakesAWeakTraceBrighter)
{
    still_picture_is(1024, 680, ramp_from_above);
    ticks_until_shown();
    EXPECT_EQ(seen().count(200, 77), 3u);

    ticks_until_shown(WAVE | CINE_ATTACK(2u));

    EXPECT_EQ(seen().count(200, 77), 150u);
}

TEST_F(Shown, WaveformHasALineAtTheLevelOfTheZebra)
{
    words[SETTINGS + CINE_CANON_SETTINGS_ZEBRA + 8] = 13;  // 70 percent in Canon's menu

    ticks_until_shown(WAVE | CINE_ZEBRA);

    EXPECT_EQ(seen().row(38, 0, 32), "############....############....");
}

TEST_F(Playback, NarrowPictureFillsTheWholeWidth)
{
    still_picture_is(512, 384, ramp);

    ticks_until_shown();

    EXPECT_THAT(light_in(0), ElementsAre(127));
    EXPECT_THAT(light_in(1), ElementsAre(127));
    EXPECT_THAT(light_in(511), ElementsAre(127 - 511 / 8));
}

TEST_F(Playback, WithAGainAPartOfTheLevelsFillsTheHeight)
{
    still_picture_is(1024, 680, gray);

    ticks_until_shown(CINE_CHOICE_MAKE(CINE_LINE, 0, 1, 0) | CINE_Y(4));  // 50 to 100 percent

    EXPECT_THAT(light_in(5), ElementsAre(127 - (800 - 511) / 4));
}

TEST_F(Playback, WhatBelongsToTheLivePictureIsLeftOut)
{
    ticks_until_shown(CINE_CHOICE_MAKE(CINE_SELECT, 0, 0, 0) | CINE_SPOT | CINE_CLIPPING);

    EXPECT_EQ(cine_playback.plan.area[6], 0u);  // the whole picture, not one line
    EXPECT_EQ(cine_playback.plan.spot, 0u);
    EXPECT_THAT(light_in(200), ElementsAre(127 - 200 / 4));
}

// ---- the other diagrams, of a picture that is all red ----

class RedPicture : public Playback {
protected:
    void SetUp() override
    {
        Playback::SetUp();
        still_picture_is(1024, 680, red);
    }
};

TEST_F(RedPicture, IsOneCellOfTheVectorscope)
{
    ticks_until_shown(VECTOR);

    EXPECT_EQ(seen(256).count(98, 0), 254u);
    EXPECT_EQ(seen(256).cells_with(0), 256u * 256u - 1);
}

TEST_F(RedPicture, IsTheSameCellWhenAPhotoHasTheColorsOfBt601)
{
    still_picture_is(1024, 680, red_of_601);
    words[STILL_RECORD + 52] = 1;

    ticks_until_shown(VECTOR);

    EXPECT_EQ(seen(256).count(98, 0), 254u);
}

TEST_F(RedPicture, FillsOnlyRedInTheRgbParade)
{
    ticks_until_shown(RGB);

    EXPECT_THAT(light_in(60), ElementsAre(0));
    EXPECT_THAT(light_in(190), ElementsAre(127));
    EXPECT_THAT(light_in(300), ElementsAre(127));
    EXPECT_THAT(light_in(400), IsEmpty());
}

TEST_F(RedPicture, HasThreeLevelsInTheYPbPrParade)
{
    ticks_until_shown(YPBPR);

    EXPECT_THAT(light_in(60), ElementsAre(127 - 217 / 8));
    EXPECT_THAT(light_in(190), ElementsAre(127 - 395 / 8));
    EXPECT_THAT(light_in(300), ElementsAre(0));
}

TEST_F(RedPicture, IsOneBarOfTheHistogram)
{
    ticks_until_shown(HISTOGRAM);

    EXPECT_EQ(seen().row(0, 104, 8, 0), "####..##");  // level 217 / 4 = 54, two columns
    EXPECT_EQ(seen().row(127, 104, 8, 0), "####..##");
    EXPECT_EQ(seen().cells_with(0), 128u * 510);  // and no other column has light
}

TEST_F(RedPicture, IsABarInEachPartOfTheRgbHistogram)
{
    words[SETTINGS + CINE_CANON_SETTINGS_HISTOGRAM] = 1;

    ticks_until_shown(HISTOGRAM);

    EXPECT_EQ(cine_playback.plan.layer[CINE_LAYER_COLUMNS], 384u);
    EXPECT_EQ(seen().row(5, 124, 8, 0), "###..###");  // red at its end, green at its beginning
    EXPECT_EQ(seen().row(5, 254, 4, 0), "##.#");      // blue at its beginning
}

TEST_F(RedPicture, IsOneBrightCellOfTheCieDiagram)
{
    ticks_until_shown(CIE);

    EXPECT_EQ(seen(256).cells_with(254), 1u);
    EXPECT_EQ(seen(256).count(187, 155), 254u);  // x = 0.64, y = 0.33
}

TEST_F(RedPicture, CieDiagramCanHaveItsAxes)
{
    ticks_until_shown(CIE | CINE_SCALE);

    EXPECT_EQ(seen(256).row(CINE_CIE_Y0, 100, 16, CINE_BESIDE_SPOT), "################");
}

TEST_F(RedPicture, HasNoCieDiagramInHlg)
{
    words[STILL_RECORD + 100] = CINE_CURVE_HLG;

    ticks(60, CIE);

    EXPECT_FALSE(is_shown());
    EXPECT_EQ(why(), uint32_t{CINE_OTHER_COLORS});
}

TEST_F(RedPicture, CieDiagramWaitsForItsMemory)
{
    live.memory_is_free = false;
    ticks(60, CIE);
    EXPECT_EQ(why(), uint32_t{CINE_NO_MEMORY});
    live.memory_is_free = true;

    ticks_until_shown(CIE, 6 * SECOND);

    EXPECT_TRUE(is_shown());
}

// ---- the work ----

struct Small {
    const char *name;
    uint32_t width, height;
};

class SmallPicture : public Playback, public WithParamInterface<Small> {};

INSTANTIATE_TEST_SUITE_P(With, SmallPicture, Values(Small{"TooFewColumns", 192, 680}, Small{"TooFewLines", 1024, 127}), CaseName{});

TEST_P(SmallPicture, HasNoDiagram)
{
    still_picture_is(GetParam().width, GetParam().height, ramp);

    ticks(60);

    EXPECT_FALSE(is_shown());
    EXPECT_EQ(why(), uint32_t{CINE_NO_PICTURE});
}

TEST_F(Playback, WorkIsSpreadOverManyTicks)
{
    EXPECT_GE(ticks_until_shown(), 10);

    EXPECT_LT(cine_playback.longest, 12000u);  // microseconds, of 20000
}

struct Height {
    const char *name;
    uint32_t height;
    int lines;
};

class HeightOfAPicture : public Playback, public WithParamInterface<Height> {};

INSTANTIATE_TEST_SUITE_P(Of, HeightOfAPicture, Values(Height{"200", 200, 200}, Height{"300", 300, 300}, Height{"680", 680, 170}, Height{"1200", 1200, 300}),
    CaseName{});

TEST_P(HeightOfAPicture, AtMost300LinesAreCopied)
{
    still_picture_is(1024, GetParam().height, ramp);

    ticks_until_shown();

    EXPECT_EQ(still.lines_copied, GetParam().lines);
}

TEST_F(Shown, DiagramStandsWithoutAnotherCopy)
{
    ticks(10 * SECOND);

    EXPECT_TRUE(is_shown());
    EXPECT_EQ(still.lines_copied, 0);
    EXPECT_EQ(unit.maps_shown, 1);
}

// ---- the user goes on ----

TEST_F(Shown, DiagramGoesAtOnceWithAnotherPicture)
{
    words[CINE_PLAYBACK_PICTURE] = PICTURE_NUMBER + 1;

    ticks(1);

    EXPECT_FALSE(is_shown());
}

TEST_F(Shown, OtherPictureGetsItsOwnDiagram)
{
    words[CINE_PLAYBACK_PICTURE] = PICTURE_NUMBER + 1;
    still.point = gray;

    ticks(1);
    ticks_until_shown();

    EXPECT_THAT(light_in(200), ElementsAre(127 - 800 / 8));
}

TEST_F(Shown, DiagramGoesAtOnceWithAnotherChoice)
{
    ticks(1, VECTOR);

    EXPECT_FALSE(is_shown());
}

TEST_F(Shown, OffTakesItAwayAtOnce)
{
    ticks(1, WAVE, 0);

    EXPECT_FALSE(is_shown());
    EXPECT_EQ(why(), uint32_t{CINE_NOT_WANTED});
}

TEST_F(Shown, MovedByAFingerItGoesAlong)
{
    cine_position[CINE_MOVES_WAVEFORM] = cine_plan_position_near(&cine_playback.plan, 400, 300);
    uint32_t to[2];
    cine_plan_corner(&cine_playback.plan, to);

    ticks(1);

    EXPECT_TRUE(is_shown());
    EXPECT_EQ(cine_playback.plan.layer[CINE_LAYER_X], to[0]);
    EXPECT_EQ(cine_playback.plan.layer[CINE_LAYER_Y], to[1]);
}

// ---- the displays ----

TEST_F(Playback, ViewfinderHasItsOwnPicture)
{
    words[CINE_DISPLAY] = FINDER;

    ticks_until_shown();

    EXPECT_EQ(cine_playback.plan.layer[CINE_LAYER_DISPLAY], FINDER);
}

TEST_F(Playback, DiagramOnlyForTheRearScreenIsNotInTheViewfinder)
{
    words[CINE_DISPLAY] = FINDER;
    ticks(60, WAVE | CINE_NOT_FINDER);
    EXPECT_FALSE(is_shown());
    words[CINE_DISPLAY] = 0;

    ticks_until_shown(WAVE | CINE_NOT_FINDER);

    EXPECT_TRUE(is_shown());
}

// ---- black sides ----

class PhotoWithBlackSides : public Playback {
protected:
    // Canon draws the photo from column 99 on, 826 wide and 600 high.
    void SetUp() override
    {
        Playback::SetUp();
        still_picture_is(1024, 682, ramp_after_104_black_columns);
        words[CINE_PLAYBACK_BLOCK] = 1024;
        words[CINE_PLAYBACK_BLOCK + 4] = 682;
        words[CINE_PLAYBACK_DRAWN] = 99;
        words[CINE_PLAYBACK_DRAWN + 4] = 10;
        words[CINE_PLAYBACK_DRAWN + 8] = 826;
        words[CINE_PLAYBACK_DRAWN + 12] = 600;
    }
};

TEST_F(PhotoWithBlackSides, IsCountedWithoutThem)
{
    ticks_until_shown();

    EXPECT_EQ(cine_playback.picture.x, 104u);  // multiples of 8
    EXPECT_EQ(cine_playback.picture.width, 816u);
    EXPECT_EQ(cine_playback.points, 816u * 300);
    EXPECT_THAT(light_in(0), ElementsAre(127));
    EXPECT_THAT(light_in(511), ElementsAre(127 - 815 / 8));
}

struct Side {
    const char *name;
    uint32_t word;  // x, y, width, height
    uint32_t value;
};

class SidesThatDoNotFit : public PhotoWithBlackSides, public WithParamInterface<Side> {};

INSTANTIATE_TEST_SUITE_P(By, SidesThatDoNotFit, Values(
    Side{"X", 0, 200}, Side{"Y", 1, 90}, Side{"Width", 2, 1025}, Side{"Height", 3, 683}), CaseName{});

TEST_P(SidesThatDoNotFit, HaveNoDiagram)
{
    words[CINE_PLAYBACK_DRAWN + 4 * GetParam().word] = GetParam().value;

    ticks(60);

    EXPECT_FALSE(is_shown());
    EXPECT_EQ(still.lines_copied, 0);
}

// ---- what is in the way ----

struct Obstacle {
    const char *name;
    uint32_t address;
    uint32_t in_the_way, good;
};

class InTheWay : public Shown, public WithParamInterface<Obstacle> {
protected:
    void SetUp() override
    {
        Shown::SetUp();
        words[GetParam().address] = GetParam().in_the_way;
    }
};

INSTANTIATE_TEST_SUITE_P(Is, InTheWay, Values(
    Obstacle{"NoPlayback", CINE_GUI_MODE, 0, CINE_GUI_PLAYBACK}, Obstacle{"AnError", CINE_ERROR, 5, 0}, Obstacle{"AnotherView", CINE_PLAYBACK_VIEW, 4, 1},
    Obstacle{"AnIndexOfPictures", CINE_PLAYBACK_PICTURES, 2, 1}, Obstacle{"PictureStillLoading", CINE_PLAYBACK_WAITS, 1, 0},
    Obstacle{"AnEnlargedPicture", CINE_PLAYBACK_ENLARGED, 1, 0}, Obstacle{"CanonsHistogramPage", CINE_PLAYBACK_PAGE, 2, 0},
    Obstacle{"ADialog", CINE_PLAYBACK_DIALOG, 0x450000, 0}, Obstacle{"ACable", CINE_OUTPUT, 2, 0}, Obstacle{"ACableIn4K", CINE_OUTPUT_4K, 4, 0},
    Obstacle{"AnotherDisplay", CINE_DISPLAY, 2, 0}), CaseName{});

TEST_P(InTheWay, TakesTheDiagramOffAtOnce)
{
    ticks(1);

    EXPECT_FALSE(is_shown());
}

TEST_P(InTheWay, NothingIsCopiedMeanwhile)
{
    ticks(60);

    EXPECT_EQ(still.lines_copied, 0);
}

TEST_P(InTheWay, EndsByItself)
{
    ticks(60);
    words[GetParam().address] = GetParam().good;

    ticks_until_shown();

    EXPECT_TRUE(is_shown());
}

// ---- clips ----

class Clip : public Playback {
protected:
    void SetUp() override
    {
        Playback::SetUp();
        words[CINE_PLAYBACK_CLIP] = 1;
        words[CINE_PLAYBACK_PLAYER] = PLAYER;
    }
    static void player_is(uint32_t state) { words[PLAYER + 0x1C] = state; }
};

TEST_F(Clip, HasADiagramWhileItStands)
{
    player_is(1);

    ticks_until_shown();

    EXPECT_TRUE(is_shown());
}

TEST_F(Clip, HasNoneWhileItRuns)
{
    player_is(1);
    ticks_until_shown();
    player_is(2);

    ticks(1);

    EXPECT_FALSE(is_shown());
}

TEST_F(Clip, HasNoneBeforeThePlayerIsThere)
{
    words[CINE_PLAYBACK_PLAYER] = 0;

    ticks(60);

    EXPECT_FALSE(is_shown());
}

// ---- words of Canon's that do not fit together ----

class WrongWord : public Shown, public WithParamInterface<Obstacle> {
protected:
    void SetUp() override
    {
        Shown::SetUp();
        words[GetParam().address] = GetParam().in_the_way;
    }
};

INSTANTIATE_TEST_SUITE_P(Is, WrongWord, Values(
    Obstacle{"RecordNotInUse", STILL_RECORD, 0, 1}, Obstacle{"RecordOfTheOtherDisplay", STILL_RECORD + 4, 1, 0},
    Obstacle{"OtherPlaceInTheRecord", STILL_RECORD + 8, STILL + 32, STILL}, Obstacle{"OtherPlaceOnTheDisplay", MEMORIES + 0x68, 0, STILL},
    Obstacle{"OtherKindOfPicture", STILL_RECORD + 16, 1, 0}, Obstacle{"OtherPartOfTheMemoryOnTheDisplay", MEMORIES + 0x6C, 2, 3},
    Obstacle{"TooWide", STILL_RECORD + 20, 1700, 1024}, Obstacle{"TooHigh", STILL_RECORD + 24, 5000, 680},
    Obstacle{"LineThatIsNoMultipleOf32Bytes", STILL_RECORD + 20, 1026, 1024}, Obstacle{"FewerLinesInMemoryThanInThePicture", STILL_RECORD + 24, 100, 680},
    Obstacle{"UnknownColors", STILL_RECORD + 52, 4, 0}, Obstacle{"NoRecordOfTheMemory", CINE_PICTURE_MEMORIES, 0, MEMORIES},
    Obstacle{"NoNumberOfThePicture", CINE_PLAYBACK_PICTURE, 0, PICTURE_NUMBER}, Obstacle{"NothingShown", DISPLAYS + 0xB4, 1, 0},
    Obstacle{"RecordInTheRom", CINE_DISPLAY_RECORD, 0xE0000000, DISPLAYS}), CaseName{});

// Canon may be writing it just now.
TEST_P(WrongWord, IsLeftAloneForAMoment)
{
    ticks(2);

    EXPECT_TRUE(is_shown());
}

TEST_P(WrongWord, TakesTheDiagramOffAfterThat)
{
    ticks(3);

    EXPECT_FALSE(is_shown());
    EXPECT_EQ(why(), uint32_t{CINE_NO_PICTURE});
}

TEST_P(WrongWord, NothingIsCopiedFromThere)
{
    ticks(6 * SECOND);

    EXPECT_EQ(still.lines_copied, 0);
}

TEST_P(WrongWord, EndsByItself)
{
    ticks(6 * SECOND);
    words[GetParam().address] = GetParam().good;

    ticks_until_shown();

    EXPECT_TRUE(is_shown());
}

class PartOfTheMemoryThatCanSleep : public Playback, public WithParamInterface<uint32_t> {};

INSTANTIATE_TEST_SUITE_P(Number, PartOfTheMemoryThatCanSleep, Values(0, 4, 5, 6, 0x80000000));

TEST_P(PartOfTheMemoryThatCanSleep, IsNeverCopied)
{
    still.high = GetParam();
    still_picture_is(1024, 680, ramp);

    ticks(60);

    EXPECT_EQ(still.lines_copied, 0);
    EXPECT_FALSE(is_shown());
}

TEST_P(PartOfTheMemoryThatCanSleep, IsNoLongerInTheWayWithTheNextPicture)
{
    still.high = GetParam();
    still_picture_is(1024, 680, ramp);
    ticks(6 * SECOND);
    still.high = 3;
    still_picture_is(1024, 680, ramp);

    ticks_until_shown();

    EXPECT_TRUE(is_shown());
}

// ---- something happens in the middle of the count ----

class InTheMiddleOfTheCount : public Playback {
protected:
    void SetUp() override
    {
        Playback::SetUp();
        still_picture_is(1600, 1200, ramp);
        for (int i = 0; i < 60 && !still.lines_copied; i++)
            ticks(1);
        ASSERT_GT(still.lines_copied, 0);
        ASSERT_LT(still.lines_copied, 300);
    }
};

TEST_F(InTheMiddleOfTheCount, NoLineOfAnotherPictureIsCopied)
{
    const int before = still.lines_copied;
    words[STILL_RECORD + 8] = STILL + 32;

    ticks(2);

    EXPECT_EQ(still.lines_copied, before);
    EXPECT_FALSE(is_shown());
}

TEST_F(InTheMiddleOfTheCount, DiagramComesWhenThePictureIsAsBefore)
{
    words[STILL_RECORD + 8] = STILL + 32;
    ticks(6 * SECOND);
    words[STILL_RECORD + 8] = STILL;

    ticks_until_shown();

    EXPECT_TRUE(is_shown());
}

TEST_F(InTheMiddleOfTheCount, OffMeansThatTheNextOneBeginsAnew)
{
    ticks(1, WAVE, 0);
    still.lines_copied = 0;

    ticks_until_shown();

    EXPECT_EQ(still.lines_copied, 300);
}

// Canon leaves its words about the picture as they are, but may use the memory for something else.
TEST_F(Playback, NoLineIsCopiedAfterThePlayback)
{
    still_picture_is(1600, 1200, ramp);
    still.playback_ends_after = 5;

    ticks(60);

    EXPECT_EQ(still.lines_copied, 5);
    EXPECT_FALSE(is_shown());
}

TEST_F(Playback, DiagramComesInTheNextPlayback)
{
    still_picture_is(1600, 1200, ramp);
    still.playback_ends_after = 5;
    ticks(60);
    playback_is_open();

    ticks_until_shown();

    EXPECT_TRUE(is_shown());
}

// ---- Canon refuses, or the unit still works ----

TEST_F(Playback, RefusedCopyIsTriedAgainAfterFiveSeconds)
{
    still.copy_is_refused = true;
    ticks(60);
    EXPECT_EQ(why(), uint32_t{CINE_NO_PICTURE});
    still.copy_is_refused = false;

    ticks_until_shown(WAVE, 6 * SECOND);

    EXPECT_TRUE(is_shown());
}

TEST_F(Playback, RefusedLayerIsTriedAgainAfterFiveSeconds)
{
    unit.refuses_colour = true;
    ticks(60);
    EXPECT_EQ(why(), uint32_t{CINE_NO_LAYER});
    unit.refuses_colour = false;

    ticks_until_shown(WAVE, 6 * SECOND);

    EXPECT_TRUE(is_shown());
}

TEST_F(Shown, RefusedNewPlaceTakesTheDiagramOff)
{
    cine_position[CINE_MOVES_WAVEFORM] = cine_plan_position_near(&cine_playback.plan, 400, 300);
    unit.refuses_show = true;

    ticks(1);

    EXPECT_FALSE(is_shown());
    EXPECT_EQ(why(), uint32_t{CINE_NO_LAYER});
}

TEST_F(Shown, RefusedNewPlaceIsTriedAgainAfterFiveSeconds)
{
    cine_position[CINE_MOVES_WAVEFORM] = cine_plan_position_near(&cine_playback.plan, 400, 300);
    unit.refuses_show = true;
    ticks(1);
    unit.refuses_show = false;

    ticks_until_shown(WAVE, 6 * SECOND);

    EXPECT_TRUE(is_shown());
}

TEST_F(Shown, DisplayWithoutARightToReadHasNoDiagram)
{
    set_byte(CINE_REAR_READS, 0);

    ticks(1);

    EXPECT_FALSE(is_shown());
    EXPECT_EQ(why(), uint32_t{CINE_NO_READ});
}

TEST_F(Shown, DisplayThatGetsItsRightToReadBackHasTheDiagramAgain)
{
    set_byte(CINE_REAR_READS, 0);
    ticks(6 * SECOND);
    set_byte(CINE_REAR_READS, 1);

    ticks_until_shown();

    EXPECT_TRUE(is_shown());
}

TEST_F(Playback, UnitOfTheLiveViewHasToBeQuietFirst)
{
    cine_waveform_state.to_stop = 1;
    ticks(60);
    EXPECT_EQ(why(), uint32_t{CINE_BUSY});
    cine_waveform_state.to_stop = 0;

    ticks_until_shown();

    EXPECT_TRUE(is_shown());
}
