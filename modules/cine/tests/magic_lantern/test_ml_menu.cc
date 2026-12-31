// The menu must print percent signs in Cine choices literally.
// Cine also needs to mark settings for saving when the user changes them outside this menu.
// How to run it: README.md
// FROM: door_ml_menu.c
#include <gmock/gmock.h>
#include <string>
#include <vector>

static std::vector<std::string> lines;

extern "C" {
void show_choices(const char *first, const char *second, const char *third);
extern int config_dirty;
void record_line(const char *text) { lines.emplace_back(text); }
}

// The selected choice and its neighbours appear exactly as written.
TEST(CineMenu, PercentSignsArePartOfTheChoice)
{
    show_choices("Off", "100%", "50%s");

    EXPECT_THAT(lines, testing::ElementsAre("Off", "100%", "50%s"));
}

// Reading the flag here also checks that a module can reach it.
TEST(CineMenu, NoChangesNeedSavingAtStartup)
{
    EXPECT_EQ(config_dirty, 0);
}
