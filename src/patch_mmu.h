#ifndef _patch_mmu_h_
#define _patch_mmu_h_

// Don't include this header file directly, instead include patch.h.
// This header only has the parts required for patching via MMU.

#if !defined(MODULE) && !defined(CONFIG_MMU_REMAP)
    // We want to fail cam builds without CONFIG_MMU_REMAP,
    // but allow module builds (modules can run on both kinds of cams)
    #error "patch_mmu.h included but CONFIG_MMU_REMAP not defined, shouldn't happen"
#endif

#include "patch.h"

struct mmu_L2_page_info
{
    uint8_t *phys_mem[16]; // 16 possible 0x10000 pages of backing ram
    uint8_t *L2_table; // L2 table used for remapping into this page,
                       // size MMU_L2_TABLE_SIZE.
    uint32_t virt_page_mapped; // what 0x100000-aligned VA page addr is mapped here
    uint32_t in_use; // currently used to back a ROM->RAM mapping?
};

struct mmu_config
{
    uint8_t *L1_table; // single region of size MMU_TABLE_SIZE
    uint32_t max_L2_tables;
    struct mmu_L2_page_info *L2_tables; // struct, not direct access to L2 mem, so we can
                                        // easily track which pages are mapped where.
    uint32_t max_64k_pages_remapped;
    uint8_t *phys_mem_pages;
    // CONFIG_MMU_RUNTIME_PAGES: more 64kB pages, taken from Canon's
    // AllocateMemory after boot or on demand (mmu_add_runtime_pages());
    // used once phys_mem_pages are all in use.
    uint32_t runtime_64k_pages;
    uint8_t **runtime_pages;
};

extern struct mmu_config global_mmu_conf; // in patch_mmu.c
extern void change_mmu_tables(uint8_t *ttbr0, uint8_t *ttbr1, uint32_t cpu_id);
void change_mmu_tables_wrapper(void);

// E_PATCH_CPU1_SUSPEND_FAIL: cpu1 did not stop within 200 ms, nothing is changed,
// and a later call can work. apply_patches() asks cpu1 once for the whole batch, before
// it changes anything.
int apply_patch(struct patch *patch);
int apply_normal_patches(void);

// Only for apply_patches() and apply_patches_together(), see patch_mmu.c.
#define CPU1_LONG_TIMEOUT_US 200000
int apply_patch_batch(struct patch *patches, uint32_t count, uint32_t timeout_us, uint32_t *bad); // in patch.c
int stop_cpu1_for_patches(const struct patch *patches, uint32_t count, uint32_t timeout_us, int *stopped);
void let_cpu1_go_on_after_patches(void);
int take_back_patches(int first, int prepared);
void *forget_patches(int first, int prepared);

// Grows the pool of remappable pages by what these patches still need (ROM
// pages not remapped yet, sections without an L2 table yet), for cams with
// CONFIG_MMU_RUNTIME_PAGES_MAX (src/patch_mmu.c). Call before apply_patches();
// task context only; allocates in small blocks, which go back to Canon once
// their pages are free again (mmu_release_step).
int mmu_reserve_pages_for_patches(const struct patch *patches, uint32_t count);

// Gives back runtime pages nothing is patched in any more, then free blocks
// (mmu_release_mode, patch_mmu.c). Call about once a second from a task on
// cpu0; busy = recording: nothing is given back until a quiet time after it.
void mmu_release_step(int busy);
void mmu_state_line(char *line, int size);  // for the logs
extern uint32_t mmu_release_mode;   // 0 keep, 1 pages back to ML, 2 blocks back to Canon
struct mmu_release_stats
{
    uint32_t pages_released;
    uint32_t blocks_freed;
    uint32_t mismatches;    // RAM copy differed from ROM: page kept
    uint32_t max_irqoff_us;
};
extern struct mmu_release_stats mmu_release_stats;

// Remaps the ROM page of addr to RAM with its content unchanged, if not yet
// done (apply_patches calls it for each patch before the batch). Waits for cpu1
// at most as long as apply_patch().
int mmu_remap_rom_page(uint32_t addr);

// The same, but it gives up after 20 ms: for a caller that tries again later.
int mmu_try_remap_rom_page(uint32_t addr);

// Like apply_patches(), but it gives up after 20 ms: for a caller that tries again
// later. 4 bytes each, on remapped pages.
int apply_patches_together(struct patch *patches, uint32_t count);

// Longest interrupts-off section of a ROM patch since boot, in us.
extern uint32_t mmu_patch_max_irqoff_us;

// How often a patch or a page was given up since boot because cpu1 did not stop in
// time (also in mmu_state_line).
extern uint32_t mmu_cpu1_timeouts;

// Sets up structures required for remapping via MMU,
// and applies compile-time specified patches from platform/XXD/include/platform/mmu_patches.h
int mmu_init(void);

#endif // _patch_mmu_h_
