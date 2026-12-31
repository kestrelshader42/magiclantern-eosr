/* Check memory as on a camera where the unit has already run, whatever the camera's header says. */
#include "door_cine_memory.h"
#undef CINE_MEMORY_PROVEN
#define CINE_MEMORY_PROVEN 1
#include "../../src/memory_check/cine_memory.c"
