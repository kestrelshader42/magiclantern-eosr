/* The stop request and page table are private. Replace processor instructions here so the real
 * patch and remote call code can run on two host threads. */
#define uintptr_t uint32_t  /* Patch addresses on the camera are 32 bits. */
#include "dryos.h"
#include "tasks.h"
#include "cpu.h"
#include "mmu_utils.h"
#include "patch.h"
#include <stdio.h>

extern uint32_t disable_interrupts(void);
extern void restore_interrupts(uint32_t before);
extern uint32_t current_core(void);
#define cli disable_interrupts
#define sei restore_interrupts
#define get_cpu_id() current_core()
#define _sync_caches() do { } while (0)
#define asm(...) do { } while (0)

/* Leave out the patches installed at boot. */
#define __PLATFORM_MMU_PATCHES_H__
static struct patch early_data_patches[1], normal_data_patches[1];
static struct function_hook_patch early_code_patches[1], normal_code_patches[1];
#include "../../../../src/patch.c"
#include "../../../../src/patch_mmu.c"
#include "../../../../src/dryos_rpc.c"
#undef asm

uint32_t is_cpu1_ready = 1;
uint32_t pending_stop(void) { return cpu1_wanted; }
uint32_t stopped_request(void) { return cpu1_stands; }

extern void forbidden_call(const char *name);
void *__mem_malloc(size_t bytes, unsigned int flags, const char *name, unsigned int line)
{
    forbidden_call("malloc");
    return NULL;
}
void __mem_free(void *at) { forbidden_call("free"); }
void wait_for_cpu1_busy_wait(struct busy_wait *wait) { forbidden_call("wait_for_cpu1_busy_wait"); }

/* An ordinary patch made before the group uses the older stop and wake calls. */
extern void stop_second(void);
extern void wake_second(int waiting);
void wait_for_cpu1_busy_wait_update_mmu(struct busy_wait *wait)
{
    stop_second();
    wait->waiting = 1;
}
void wake_cpu1_busy_wait(struct busy_wait *wait)
{
    wake_second(wait->waiting);
    wait->waiting = 0;
}

/* The host can write a mapped page directly. It needs no cache or translation table instructions. */
int32_t split_l1_supersection(uint32_t a, uint32_t b) { return 0; }
void replace_section_with_l2_table(uint32_t a, uint32_t b, uint32_t c, uint32_t d) {}
void replace_rom_page(uint32_t a, uint32_t b, uint32_t c, uint32_t d) {}
uint32_t get_l2_largepage_flags_from_l1_section(uint32_t a, uint32_t b) { return 0; }
void dcache_clean(uint32_t a, uint32_t b) {}
void icache_invalidate(uint32_t a, uint32_t b) {}
void dcache_clean_multicore(uint32_t a, uint32_t b) {}
void *memcpy_dryos(void *to, const void *from, uint32_t count) { return memcpy(to, from, count); }
int get_ms_clock(void) { return 0; }

static struct mmu_L2_page_info table;

void map_first_two_pages(uint8_t *program)
{
    static uint8_t level_one[MMU_L1_TABLE_SIZE];
    table.phys_mem[0] = program;
    table.phys_mem[1] = program + MMU_PAGE_SIZE;
    table.virt_page_mapped = (uint32_t)program;
    table.in_use = 1;
    global_mmu_conf = (struct mmu_config){ .L1_table = level_one, .L2_tables = &table, .max_L2_tables = 1 };
    mmu_globals_initialised = 1;
}

void offer_spare_page(uint8_t *copy) { runtime_pages[0] = copy; }
uint8_t *third_page_copy(void) { return table.phys_mem[2]; }
int release_third_page(void) { return mmu_release_page(&table, 0, 2); }

/* Size the input for this camera. Leave the first two words free for the last-slot checks. */
static int fill_patch_table(uint32_t count, uint32_t *program)
{
    struct patch list[MAX_PATCHES + 1] = {0};
    for (uint32_t i = 0; i < count; ++i)
    {
        list[i].addr = (uint8_t *)&program[i + 2];
        list[i].old_value = program[i + 2];
        list[i].new_value = ~list[i].old_value;
        list[i].size = 4;
    }
    return apply_patches_together(list, count);
}

int leave_one_slot(uint32_t *program) { return fill_patch_table(MAX_PATCHES - 1, program); }
int apply_one_too_many(uint32_t *program) { return fill_patch_table(MAX_PATCHES + 1, program); }
int patch_table_full(void) { return num_patches == MAX_PATCHES; }

extern void receive_message(void *value);
/* The patch code sends calls with interrupts masked. Put standalone calls in the same context. */
int send_without_waiting(int value)
{
    struct RPC_args args = { receive_message, (void *)value };
    uint32_t before = cli();
    int result = request_RPC_now(&args);
    sei(before);
    return result;
}

void repeat_message(void)
{
    uint32_t before = cli();
    repeat_RPC();
    sei(before);
}
