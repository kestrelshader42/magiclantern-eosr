/* Four sources that work closely together, as they are, for their tests: cine_canon_api.c, cine_hooks_driver.c, diagrams/cine_picture_lines_driver.c
 * and diagrams/cine_waveform_task.c. With a way in to the task and the hooks, which are static there. */
#include "fake_ml_headers.h"
static int looks, until;
#define TASK_LOOP while (looks-- > 0 || get_ms_clock() < until)
#include "cine_waveform.h"
/* Canon's record of its copy channels stands at a low address, which a PC gives to nobody */
extern uint32_t test_channels[16], test_timers;     /* and the handle of its free timers */
#undef CINE_COPY_CHANNELS
#define CINE_COPY_CHANNELS ((uint32_t)test_channels)
#undef CANON_GUI_TIMERS
#define CANON_GUI_TIMERS ((uint32_t)&test_timers)
#include "../../src/diagrams/cine_picture_lines_driver.c"
#include "../../src/cine_canon_api.c"
#include "../../src/cine_hooks_driver.c"
#include "../../src/diagrams/cine_waveform_task.c"

const void *door_task_itself(void) { return waveform_task; }
void door_task(int times) { looks = times; until = 0; waveform_task(0); }
void door_task_until(int ms) { looks = 0; until = ms; waveform_task(0); }
uint32_t door_hook(uint32_t which)
{
    void (*const all[])(void) = { hook_display_path, hook_level_unit, hook_draw_frames };
    return (uint32_t)all[which];
}
uint32_t door_hook_make(uint32_t address) { struct patch two[2]; return make_hook(address, hook_display_path, "", two); }
