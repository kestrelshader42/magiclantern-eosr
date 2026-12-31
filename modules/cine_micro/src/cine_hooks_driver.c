/* The changes in Canon's program for the camera's own waveform, for false color and the markers, and how they are put in. The two for the entry in Canon's
 * menu are in cine_menu_canon_api.c, they are put in here too. When: cine_waveform_task.c. */
#include "dryos.h"
#include "property.h"
#include "patch.h"
#include "tasks.h"
#include "cine_ml.h"
#include "cine_waveform.h"
#include "cine_markers.h"
#include "cine_menu_canon_api.h"
#include "cine_menu_hooks.h"
#include "cine_hooks.h"

#define CORE_0 0

#define TEXT_OF(x) TEXT_OF_(x)
#define TEXT_OF_(x) #x
extern uint32_t cine_opening_decide(uint32_t parameters, uint32_t zero, uint32_t one) __attribute__((used));

/* Lets the waveform unit open together with the live view, when cine_opening_decide() says yes. Canon prepares the display path of a live view here
 * and clears four words of its parameters: r0 parameters, r4 0, r5 1. The last of the four switches the waveform unit on, so it gets our answer. */
static void __attribute__((noreturn,noinline,naked,aligned(4))) hook_display_path(void)
{
    asm(
        "push.w {r0-r5, r12, lr}\n"
        "mov    r1, r4\n"
        "mov    r2, r5\n"
        "mrs    r4, apsr\n"
        "bl     cine_opening_decide\n"
        "msr    apsr_nzcvq, r4\n"
        "mov    lr, r0\n"
        "ldr    r0, [sp]\n"
        "ldr    r4, [sp, #16]\n"

        // overwritten instructions, the last one with our answer
        "str    r4, [r0, #0x44]\n"
        "str    r4, [r0, #0x4c]\n"
        "str    r4, [r0, #0x58]\n"
        "str.w  lr, [r0, #0x5c]\n"

        "pop.w  {r0-r5, r12, lr}\n"
        "ldr.w  pc, =" TEXT_OF(CINE_HOOK_BACK) "\n"
        ".ltorg\n"
    );
}

/* Canon switches the ranges of brightness of a display for each picture: r0 display, r1 on, r2 0. r1 becomes our answer. Its first
 * instruction has saved the registers that we may change, but not r0, r2 and r3 */
static void __attribute__((noreturn,noinline,naked,aligned(4))) hook_level_unit(void)
{
    asm(
        "push.w {r0, r2, r3, lr}\n"
        "mov    r2, lr\n"
        "bl     cine_false_color_unit_override\n"
        "mov    r1, r0\n"
        "pop.w  {r0, r2, r3, lr}\n"

        // overwritten instructions; the flags of the last one are used behind it
        "movs   r4, #0\n"
        "mov    r5, r2\n"
        "mov    r6, r1\n"
        "cmp    r0, #1\n"

        "ldr.w  pc, =" TEXT_OF(CINE_LEVEL_HOOK_BACK) "\n"
        ".ltorg\n"
    );
}

/* Canon is about to clear the layer of the focus frames and to draw its objects: r0 the picture, r5 the table, r6 how many. The last two
 * become ours */
static void __attribute__((noreturn,noinline,naked,aligned(4))) hook_draw_frames(void)
{
    asm(
        "push.w {r0, r5, r6, lr}\n"
        "add    r0, sp, #4\n"
        "bl     cine_markers_list_replace\n"
        "pop.w  {r0, r5, r6, lr}\n"

        // overwritten instructions
        "movs   r2, #0\n"
        "mov    r1, r2\n"
        "ldr    r3, =" TEXT_OF(CINE_FN_FRAMES_CLEAR) "\n"
        "blx    r3\n"
        "movs   r4, #0\n"

        "ldr.w  pc, =" TEXT_OF(CINE_FRAMES_HOOK_BACK) "\n"
        ".ltorg\n"
    );
}

/* Does a menu hold the live view off just now? Only then a hook may go into Canon's program. Playback and a clip do not count. 1: yes. */
int cine_hooks_live_view_is_held(void)
{
    return !lv && CURRENT_GUI_MODE && !PLAY_OR_QR_MODE && !RECORDING;
}

/* A hook in two words, where it goes to and then the jump: for a patch of 8 bytes apply_patches() takes memory, and may wait for it.
 * The program is the known one, so what stands there now is what has to stand there */
static uint32_t make_hook(uint32_t address, void (*target)(void), const char *description, struct patch patches[2])
{
    struct function_hook_patch hook =
    {
        .patch_addr = address,
        .target_function_addr = (uint32_t)target,
        .description = description,
    };
    union { uint8_t bytes[8]; uint32_t words[2]; } code;
    struct patch whole;
    memcpy(hook.orig_content, (const void *)address, sizeof(hook.orig_content));
    if (address % 4 || convert_f_patch_to_patch(&hook, &whole, code.bytes))
        return 1;
    for (uint32_t i = 0; i < 2; i++)
        patches[i] = (struct patch)
        {
            .addr = (uint8_t *)address + 4 * (1 - i),
            .old_value = cine_canon.read(address + 4 * (1 - i)),
            .new_value = code.words[1 - i],
            .size = 4,
            .is_instruction = 1,
            .description = description,
        };
    return 0;
}

struct cine_refused cine_refused;

/* Keeps where and why Magic Lantern has refused a change, for the log. step: 1 to 5, which part of the work. Returns the error as it came, 0:
 * none. */
static int note_refusal(uint32_t step, const struct patch *patch, int error)
{
    if (error)
    {
        cine_refused.step = step;
        cine_refused.address = (uint32_t)patch->addr;
        cine_refused.error = error;
    }
    return error;
}

/* Core 1 did not come in time: nothing is changed, and the next try can be good */
static uint32_t why_refused(int error)
{
    return !error ? CINE_FINE : error == E_PATCH_CPU1_SUSPEND_FAIL ? CINE_NEXT_LIVE_VIEW : CINE_NO_PATCH;
}

/* On core 0, while the live view is stopped. All or none. CINE_NEXT_LIVE_VIEW: the live view comes back, or core 1 is busy, so not now.
 *
 * Nobody runs half of a hook: core 1 waits until all words are in, and no other task of core 0 runs meanwhile. Nor was a task held up in the
 * middle of these 8 bytes before: Canon opens its display path only for a live view, and that has been off for STOPPED_MS. The other functions
 * run in tasks of core 0, and nothing in these 8 bytes waits. So a task more urgent than ours is through them, and any other one had
 * STOPPED_MS for a few instructions */
static uint32_t apply_changes(struct patch *patches, uint32_t count)
{
    if (note_refusal(1, patches, mmu_reserve_pages_for_patches(patches, count)))
        return CINE_NO_PATCH;
    /* The slow part, 64 KB for each page, changes no byte that Canon's program sees */
    for (uint32_t i = 0; i < count; i++)
    {
        const int error = note_refusal(2, &patches[i], mmu_try_remap_rom_page((uint32_t)patches[i].addr));
        if (error)
            return why_refused(error);
    }
    /* Nothing here waits, so no other task of this core can start the live view between the look and the last word */
    const uint32_t before = cli();
    const uint32_t why = !cine_hooks_live_view_is_held() ? CINE_NEXT_LIVE_VIEW : why_refused(note_refusal(3, patches, apply_patches_together(patches, count)));
    sei(before);
    return why;
}

/* The hooks run on core 1 too. Before that core takes part, only core 0 would see the changes */
static uint32_t why_no_change(void)
{
    return cine_core_number() != CORE_0 || !is_cpu1_ready ? CINE_NO_PATCH : !cine_canon_is_known() ? CINE_OTHER_PROGRAM : CINE_FINE;
}

/* Makes the two changes for the waveform unit: the hook that opens it with the live view, and the lists that give it the right to write. Our task
 * calls it when the live view has been off for a moment.
 * Returns CINE_FINE: they are in, and stay until the camera is switched off. CINE_NEXT_LIVE_VIEW: not now, ask again. Any other: refused. */
uint32_t cine_hooks_waveform_apply(void)
{
    const uint32_t why = why_no_change(), lists = cine_canon.read(CINE_LIST_WORD);
    if (why)
        return why;
    if (!cine_lists_make())
        return CINE_OTHER_PROGRAM;
    /* The lists first: without them the unit has no right to write, and gets no address */
    struct patch patches[3] =
    {
        {
            .addr = (uint8_t *)CINE_LIST_WORD,
            .old_value = lists,
            .new_value = (uint32_t)cine_lists,
            .size = 4,
            .description = "Waveform: the unit may write into memory",
        },
    };
    if (make_hook(CINE_HOOK, hook_display_path, "Waveform: unit opens with the live view", patches + 1))
        return CINE_NO_PATCH;
    return apply_changes(patches, COUNT(patches));
}

struct cine_hook cine_hooks[CINE_HOOKS] =
{
    [CINE_HOOK_COLOURS] = { hook_level_unit,  CINE_LEVEL_HOOK,  "False color: ranges of the display stay on" },
    [CINE_HOOK_MARKERS] = { hook_draw_frames, CINE_FRAMES_HOOK, "Markers: drawn before Canon's frames" },
    [CINE_HOOK_MENU_TEXT]  = { cine_hook_menu_text,  CANON_HOOK_MENU_TEXT,  "Canon's menu: name of our entry" },
    [CINE_HOOK_MENU_START] = { cine_hook_menu_start, CANON_HOOK_MENU_START, "Canon's menu: our entry opens our page" },
};

/* The two functions for the entry in Canon's menu run in Canon's task CtrlSrv, also just now. When that task itself puts the change in, between
 * two of its own jobs, it cannot be in the middle of the words that change.
 *
 * apply_changes() asks for the pages once more. They are there from a moment before, so that costs nothing. Only when Canon's task comes later than 5 seconds
 * can Magic Lantern have given them back: then this task makes the copy of 64 KB itself, which takes a moment and is no harm */
static struct { volatile uint32_t asked, done; uint32_t hook, why; struct patch patches[2]; } menu_job;

/* Puts the change for Canon's menu in. Canon's own task runs this, called by a timer, see above. time and unused are what Canon's timer gives, we
 * need neither. */
static void apply_in_canons_task(int time, void *unused)
{
    if (!menu_job.asked)
        return;
    menu_job.why = cine_core_number() != CORE_0 ? CINE_NO_PATCH : apply_changes(menu_job.patches, COUNT(menu_job.patches));
    menu_job.asked = 0;
    __atomic_store_n(&menu_job.done, 1, __ATOMIC_RELEASE);
}

/* CINE_NEXT_LIVE_VIEW: not yet, ask again */
static uint32_t request_in_canons_task(uint32_t i)
{
    if (!menu_job.hook)
    {
        if (make_hook(cine_hooks[i].address, cine_hooks[i].target, cine_hooks[i].description, menu_job.patches)
            || note_refusal(4, menu_job.patches, mmu_reserve_pages_for_patches(menu_job.patches, COUNT(menu_job.patches))))
            return CINE_NO_PATCH;
        for (uint32_t k = 0; k < COUNT(menu_job.patches); k++)     /* the slow part here, not in Canon's task */
        {
            const int error = note_refusal(5, &menu_job.patches[k], mmu_try_remap_rom_page((uint32_t)menu_job.patches[k].addr));
            if (error)
                return why_refused(error);
        }
        menu_job.done = 0;
        menu_job.hook = i + 1;
        __atomic_store_n(&menu_job.asked, 1, __ATOMIC_RELEASE);
        if (cine_timer_is_refused(cine_canon.in_canons_task(apply_in_canons_task)))
        {
            menu_job.asked = menu_job.hook = 0;
            return CINE_NEXT_LIVE_VIEW;
        }
    }
    for (int k = 0; k < 50 && !menu_job.done; k++)
        msleep(20);
    if (!__atomic_load_n(&menu_job.done, __ATOMIC_ACQUIRE) || menu_job.hook != i + 1)
        return CINE_NEXT_LIVE_VIEW;
    menu_job.hook = 0;
    return menu_job.why;
}

/* Puts one hook into Canon's program: false color, markers, or one of the two for Canon's menu. Our task calls it when the live view has been off
 * for a moment.
 * i: CINE_HOOK_... Returns the same as cine_hooks_waveform_apply(). */
uint32_t cine_hooks_hook_apply(uint32_t i)
{
    struct patch patches[2];
    const uint32_t why = why_no_change();
    if (why)
        return why;
    if (CINE_HAS_MENU && (i == CINE_HOOK_MENU_TEXT || i == CINE_HOOK_MENU_START))
        return request_in_canons_task(i);
    if (make_hook(cine_hooks[i].address, cine_hooks[i].target, cine_hooks[i].description, patches))
        return CINE_NO_PATCH;
    return apply_changes(patches, COUNT(patches));
}
