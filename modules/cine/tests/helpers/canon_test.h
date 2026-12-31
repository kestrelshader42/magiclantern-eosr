// A test with the model of Canon's menu, dialogs and timers (fake_canon_menu.h), as after switching the camera on.
// Whatever would have stopped a camera fails the test at its end.
#ifndef CINE_CANON_TEST_H
#define CINE_CANON_TEST_H
#include <gmock/gmock.h>
#include <cstdint>

extern "C" {
#include "fake_canon_menu.h"
}

using CanonItem = struct canon_item;  // a function has the same name

class CanonTest : public testing::Test {
protected:
    void SetUp() override { canon_begin(); }
    void TearDown() override { EXPECT_EQ(canon.faults, 0u) << "Canon would have stopped the camera"; }
};

#endif
