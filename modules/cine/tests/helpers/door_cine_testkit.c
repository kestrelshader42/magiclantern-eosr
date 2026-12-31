/* The source as it is, with fake_testkit_headers.h in place of Magic Lantern's headers. */
#include "fake_testkit_headers.h"
#include "../../src/selftest/cine_testkit.c"

/* The stack of the task, as the task uses it: from its end */
void door_use_stack(int bytes) { memset((char *)stack + sizeof(stack) - bytes, 0, bytes); }
