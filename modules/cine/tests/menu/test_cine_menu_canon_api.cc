// The Canon-style menu reaches Canon through two tables, cine_menu_api and cine_number_api.
// Each entry has to call the function of its name, with its values in Canon's order.
// How to run it: README.md
// FROM: door_cine_menu_canon_api.c
#include "mock_canon_menu.h"

extern "C" {
#include "cine_menu.h"
}

using testing::Return;
using testing::Values;
using testing::WithParamInterface;

static size_t bytes_asked;
static void *memory_given;

extern "C" {
uint32_t cine_menu_is_hooked(void) { return 7; }
void *test_malloc(size_t bytes)
{
    bytes_asked = bytes;
    return memory_given;
}
void test_free(void *) {}
}

static const auto &menu = cine_menu_api;
static const auto &number = cine_number_api;

// ---- entries that only tell Canon something ----

using Order = CanonEntry<void>;
class MenuOrder : public CanonMenuTest, public WithParamInterface<Order> {};

TEST_P(MenuOrder, ReachesItsFunction)
{
    EXPECT_CALL(canon, call(GetParam().function, BeginWith(GetParam().values)));

    GetParam().use();
}

INSTANTIATE_TEST_SUITE_P(Page, MenuOrder, Values(
    Order{"Title", "CANON_PAGE_TITLE", [] { menu.title(1, 2); }, {1, 2}},
    Order{"MenuField", "CANON_PAGE_MENU_FIELD", [] { menu.menu_field(1, 2); }, {1, 2}},
    Order{"Touch", "CANON_PAGE_TOUCH", [] { menu.touch(1, Address{2}, 6, 4, 5, 7, Address{8}); }, {1, 2, 6, 4, 5, 7}},
    Order{"Rows", "CANON_PAGE_ROWS", [] { menu.rows(1, Address{2}, 3, 4); }, {1, 2, 3, 4}},
    Order{"TouchFields", "CANON_PAGE_TOUCH_FIELDS", [] { menu.touch_fields(1, Address{2}, 3); }, {1, 2, 3}},
    Order{"Show", "CANON_PAGE_SHOW", [] { menu.show(1); }, {1}},
    Order{"Remove", "CANON_PAGE_REMOVE", [] { menu.remove(1); }, {1}},
    Order{"ListOpens", "CANON_PAGE_LIST_OPENS", [] { menu.list_opens(1); }, {1}},
    Order{"ListCloses", "CANON_PAGE_LIST_CLOSES", [] { menu.list_closes(1); }, {1}}), entry_name<void>);

INSTANTIATE_TEST_SUITE_P(Item, MenuOrder, Values(
    Order{"Lists", "CANON_DIALOG_LISTS",
          [] { menu.lists(1, Address{2}, Address{3}, Address{4}, 5); }, {1, 2, 3, 4, 5}},
    Order{"Set", "CANON_DIALOG_SET", [] { menu.set(1, 2, Address{3}, 4, 5); }, {1, 2, 3, 4, 5}},
    Order{"Get", "CANON_DIALOG_GET", [] { menu.get(1, 2, Address{3}, Address{4}, 5); }, {1, 2, 3, 4, 5}},
    Order{"Focus", "CANON_DIALOG_FOCUS", [] { menu.focus(1, Address{2}); }, {1, 2}},
    Order{"Value", "CANON_DIALOG_LIST_VALUE", [] { menu.value(1, 2, 3); }, {1, 2, 3}},
    Order{"Draw", "dialog_refresh", [] { menu.draw(1); }, {1}},
    Order{"Grey", "CANON_DIALOG_LIST_GREY", [] { menu.grey(1, 2, 3, 4); }, {1, 2, 3, 4}},
    Order{"Visible", "CANON_DIALOG_ITEM_VISIBLE", [] { menu.visible(1, 2, 3); }, {1, 2, 3}}), entry_name<void>);

INSTANTIATE_TEST_SUITE_P(Reason, MenuOrder, Values(
    Order{"Make", "CANON_REASON_MAKE", [] { menu.reason_make(Address{1}, 2, 30, 33); }, {1, 2, 30, 33}},
    Order{"Open", "CANON_REASON_OPEN", [] { menu.reason_open(1, 2, Address{3}); }, {1, 2, 3}}), entry_name<void>);

INSTANTIATE_TEST_SUITE_P(FieldForAFinger, MenuOrder, Values(
    Order{"State", "CANON_TOUCH_STATE",
          [] { menu.touch_state(1, 2, Address{3}, 24, Address{5}, 6); }, {1, 2, 3, 24, 5, 6}},
    Order{"More", "CANON_TOUCH_FIELDS", [] { menu.touch_more(1, Address{2}, 3); }, {1, 2, 3}}), entry_name<void>);

INSTANTIATE_TEST_SUITE_P(Drawing, MenuOrder, Values(
    Order{"Lock", "CANON_DRAWING_LOCK", [] { menu.lock(); }, {}},
    Order{"Hold", "CANON_DRAWING_HOLD", [] { menu.hold(); }, {}},
    Order{"Unlock", "CANON_DRAWING_UNLOCK", [] { menu.unlock(); }, {}},
    Order{"Resume", "CANON_DRAWING_RESUME", [] { menu.resume(); }, {}}), entry_name<void>);

INSTANTIATE_TEST_SUITE_P(PageWithANumber, MenuOrder, Values(
    Order{"Frames", "CANON_PAGE_FRAMES", [] { number.frames(1, Address{2}, 3); }, {1, 2, 3}},
    Order{"Focus", "CANON_PAGE_FOCUS", [] { number.focus(1, 2); }, {1, 2}},
    Order{"OnlyTouch", "CANON_TOUCH_ONLY", [] { number.only_touch(1, Address{2}, 3); }, {1, 2, 3}},
    Order{"Look", "CANON_TOUCH_LOOK", [] { number.look(1, 2, 3); }, {1, 2, 3}},
    Order{"Move", "CANON_DIALOG_MOVE", [] { number.move(1, 2, 3, 4); }, {1, 2, 3, 4}}), entry_name<void>);

// ---- entries that give back what Canon answers ----

using Question = CanonEntry<uint32_t>;
class MenuQuestion : public CanonMenuTest, public WithParamInterface<Question> {};

TEST_P(MenuQuestion, GivesBackCanonsAnswer)
{
    EXPECT_CALL(canon, call(GetParam().function, BeginWith(GetParam().values))).WillOnce(Return(0x77u));

    const uint32_t answer = GetParam().use();

    EXPECT_EQ(answer, 0x77u);
}

INSTANTIATE_TEST_SUITE_P(Page, MenuQuestion, Values(
    Question{"Make", "CANON_PAGE_MAKE", [] { return menu.make(1, Address{2}, Address{3}); }, {1, 2, 3}},
    Question{"Dialog", "CANON_PAGE_DIALOG", [] { return menu.dialog(1); }, {1}},
    Question{"TitleDialog", "CANON_PAGE_TITLE_DIALOG", [] { return menu.title_dialog(1); }, {1}},
    Question{"RowEvent", "CANON_PAGE_ROW_EVENT", [] { return menu.row_event(1, 2, 3, 4); }, {1, 2, 3, 4}},
    Question{"TouchIsOn", "CANON_TOUCH_IS_ON", [] { return number.touch_is_on(); }, {}}), entry_name<uint32_t>);

// Canon's own function for a field stands in the state of the page. A row says its item twice: it is the focus too.
INSTANTIATE_TEST_SUITE_P(FunctionInAState, MenuQuestion, Values(
    Question{"Row", "FUNCTION_IN_A_STATE",
             [] { return menu.ask(FUNCTION_IN_A_STATE, 5, 6, Address{7}); }, {5, 5, 6, 7}},
    Question{"Digit", "FUNCTION_IN_A_STATE",
             [] { return number.finger(FUNCTION_IN_A_STATE, 3, 4, 7, Address{8}); }, {3, 4, 7, 8}},
    Question{"Arrow", "FUNCTION_IN_A_STATE",
             [] { return number.arrow(FUNCTION_IN_A_STATE, 9, Address{2}); }, {9, 2}}), entry_name<uint32_t>);

// ---- what needs no function of Canon's ----

class MenuTable : public CanonMenuTest {};

TEST_F(MenuTable, ReadsAWordOfTheCamera)
{
    word_at(PROGRAM) = 28;

    EXPECT_EQ(menu.read(PROGRAM), 28u);
}

TEST_F(MenuTable, WritesAWordOfTheCamera)
{
    menu.write(PROGRAM, 4);

    EXPECT_EQ(word_at(PROGRAM), 4u);
}

TEST_F(MenuTable, ActiveIsWhatTheHooksAnswer)
{
    EXPECT_EQ(menu.active(), 7u);  // what cine_menu_is_hooked() answers above
}

TEST_F(MenuTable, TakesMemoryForTheDescriptions)
{
    uint32_t memory[75];
    memory_given = memory;

    const uint32_t *room = cine_video_page_memory_take(300);

    EXPECT_EQ(room, memory);
    EXPECT_EQ(bytes_asked, 300u);
}

TEST_F(MenuTable, SaysWhenThereIsNoMemory)
{
    memory_given = nullptr;

    EXPECT_EQ(cine_video_page_memory_take(300), nullptr);
}
