/* The module "cine", exposure and framing tools for movies: this file starts it and hears the buttons and fingers. README.rst says what the
 * user gets, ARCHITECTURE.md how the parts work together, cine_waveform.h which file does what for the diagrams.
 *
 * Nothing of Canon's program is changed before the module runs, and Magic Lantern does not load it after a crash. */
#include "dryos.h"
#include "module.h"
#include "cine_ml.h"
#include "cine_waveform.h"
#include "cine_testkit.h"
#include "cine_menu_canon_api.h"
#include "cine_quick.h"

/* Starts the module: the task that does all the work, the page Cine in the menu, and what the tests need. Magic Lantern calls it once when it
 * loads the module.
 * Returns CBR_RET_ERROR on another camera or firmware, or when Canon has no room for the task. Then nothing of the module runs. */
static unsigned int cine_init(void)
{
    if (!is_camera(CINE_CAMERA, CINE_FIRMWARE))
    {
        printf("cine: EOS %s, firmware %s only\n", CINE_CAMERA, CINE_FIRMWARE);
        return CBR_RET_ERROR;
    }
    if (!cine_waveform_start())
    {
        printf("cine: no task\n");
        return CBR_RET_ERROR;
    }
    cine_page_menu_add();
#if defined CONFIG_CINE_SELFTEST || defined CONFIG_CINE_MEMORY_CHECK
    if (!cine_testkit_task_create())
        printf("cine: no task for the tests\n");
#endif
#ifdef CONFIG_CINE_SELFTEST
    cine_selftest_menu_add();
#endif
    return 0;
}

static const struct event *volatile given;  /* it comes from us and is not asked again */

/* Each button and touch, before Magic Lantern or Canon does anything with it. 0: nobody else gets it */
static unsigned int offer_event(unsigned int ctx)
{
    struct event *const event = (struct event *)ctx;
    if (event == given)
        return 1;
#if defined CONFIG_CINE_SELFTEST || defined CONFIG_CINE_MEMORY_CHECK
    if (event->type == 0 && cine_testkit_key_take(event->param))   /* while a test runs: a button of the user stops it */
        return 0;
#endif
    /* A finger on the quick row, or a long press of its button (cine_quick.h). Also asked while Magic Lantern's menu is there: then only for
     * what was pressed before the menu came */
    if (cine_quick_event_claim((const volatile uint32_t *)event, gui_menu_shown()))
        return 0;
    return 1;
}

/* Hands on a button that the quick row has held back to see whether it is pressed long. It was a short press, so the camera gets it now: first
 * Magic Lantern, then Canon, as if it came just now. While the row is open in the viewfinder, a short SET presses the button of the row instead,
 * and the camera does not get it.
 * slot: the four words of the event: type, number, object, argument. */
void cine_event_deliver(const uint32_t *slot)
{
    if (cine_quick_keys_event_claim(slot))
        return;     /* with the row in the viewfinder open a short SET presses its button */
    struct event event = { .type = slot[0], .param = slot[1], .obj = (void *)slot[2], .arg = slot[3] };
    given = &event;
    const int others = handle_common_events_by_feature(&event);
    given = 0;
    if (others == 0 || event.param < 0)
        return;
    void (*canon)(struct event *) = ((void (**)(struct event *))CANON_GUI_FUNCTIONS)[0];
    canon(&event);
}

MODULE_INFO_START()
    MODULE_INIT(cine_init)
MODULE_INFO_END()

MODULE_CBRS_START()
    MODULE_CBR(CBR_KEYPRESS_RAW_FIRST, offer_event, 0)
MODULE_CBRS_END()
