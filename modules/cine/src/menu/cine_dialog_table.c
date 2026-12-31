/* No hardware: works with Canon's functions and memory.
 * The table in which Canon's window system finds its dialogs (cine_dialog.h), with places for those of Magic Lantern.
 *
 * A dialog is made by its number. One word in the RAM leads to the table: how many there are, then for each of them the way from the start of the
 * table to its description, as a 32-bit sum that may run over. So a table in the RAM can lead to descriptions in the ROM. Canon looks a
 * number up in this one table only. Therefore Magic Lantern's table has all of Canon's too, and its own behind them. How many Canon has depends on the
 * firmware.
 *
 * A number that is not in the table gives an empty dialog and no error, and stops the camera when the user changes the language while that
 * dialog is open. So the word is looked at right before each dialog that Magic Lantern makes, and at every tick while one is open. */
#include "cine_dialog.h"

uint32_t cine_live_table[1u + CANON_DIALOG_COUNT + LIVE_DIALOGS];
static uint32_t built; /* worker only */

/* The other task sees what was written before this point first */
#define BARRIER() __atomic_thread_fence(__ATOMIC_SEQ_CST)

/* Reads a word of Canon's memory. */
static uint32_t word(uint32_t address)
{
    return cine_live_dialog_api.read(address);
}

/* The address of our table, as Canon has to have it. */
static uint32_t own_table(void)
{
    return (uint32_t)(uintptr_t)cine_live_table;
}

/* Once only: Canon's part is in the ROM and never changes. A number of ours leads to a dialog of Canon's until its own is written, so
 * that the table is whole at every moment. */
static void build_table(void)
{
    if (built)
        return;
    for (uint32_t i = 1u; i < 1u + CANON_DIALOG_COUNT + LIVE_DIALOGS; ++i)
        cine_live_table[i] = CANON_DIALOGS + word(CANON_DIALOGS + 4u * (i <= CANON_DIALOG_COUNT ? i : LIVE_DIALOG_MODEL)) - own_table();
    cine_live_table[0] = CANON_DIALOG_COUNT + LIVE_DIALOGS;
    built = 1u;
}

/* Does Canon use our table now? Only looks, writes nothing. 1: yes, Canon finds our dialogs by their numbers. */
uint32_t cine_live_table_is_active(void)
{
    return word(CANON_DIALOG_TABLE) == own_table();
}

/* Canon writes the word once, when its window system starts; before that it is 0. If Canon ever writes it again, Magic Lantern's table goes in again at
 * the next look. A table that is neither Canon's nor ours is left alone. */
uint32_t cine_live_table_install(void)
{
    if (cine_live_table_is_active())
        return 1u;
    if (word(CANON_DIALOG_TABLE) != CANON_DIALOGS || word(CANON_DIALOGS) != CANON_DIALOG_COUNT || !cine_live_dialog_model_is_known(CANON_DIALOGS))
        return 0u;
    build_table();
    if (word(CANON_DIALOG_TABLE) != CANON_DIALOGS) /* asked again, because the copy takes a while */
        return 0u;
    BARRIER(); /* the whole table before Canon can find it */
    cine_live_dialog_api.write(CANON_DIALOG_TABLE, own_table());
    BARRIER(); /* and that before anybody asks for a number of ours */
    return 1u;
}

/* The number by which Canon finds the dialog of this owner: ours stand behind all of Canon's. */
uint32_t cine_live_table_number(uint32_t owner)
{
    return 1u + CANON_DIALOG_COUNT + owner;
}

/* From now on the number of this owner leads to this description. Called after the description is written and before Canon makes a dialog from it:
 * on Canon's GUI task, or by the worker for the pages of the menu.
 * resource: the description, it has to stay where it is. */
void cine_live_table_entry_write(uint32_t owner, const uint32_t *resource)
{
    BARRIER(); /* the whole dialog before the way to it */
    ((volatile uint32_t *)cine_live_table)[cine_live_table_number(owner)] = (uint32_t)(uintptr_t)resource - own_table();
    BARRIER();
}
