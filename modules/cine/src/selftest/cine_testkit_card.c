/* Runs in the camera: the log of the self-tests (page Debug) and of the Memory Check (page Cine), lines in memory, and one file on the card. See cine_testkit.h.
 *
 * The logs hold numbers of the live view only: nothing about the user, the camera body, the lens, the time or the place. */
#include "dryos.h"
#include "bmp.h"
#include "menu.h"
#include "property.h"
#include "cine_ml.h"
#include "cine_waveform.h"
#include "cine_testkit.h"

#define LOG_BYTES 24576
static char *log_text;              /* only while a test runs */
static const char *log_file;
static int log_used;
static int log_waits, log_refused, log_tried;   /* the last one is not on the card yet: so often refused, and when it was tried */

/* Adds to the log in memory, as with printf(). When the log is full the rest is left out. Without a log nothing happens. */
void cine_testkit_log_write(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    if (log_text && log_used < LOG_BYTES - 1)
        log_used += vsnprintf(log_text + log_used, LOG_BYTES - 1 - log_used, fmt, ap);     /* Canon's writes one byte more than it is told */
    va_end(ap);
    log_used = MIN(log_used, LOG_BYTES - 1);
}

/* The card belongs to a clip while it runs */
int cine_testkit_log_save(void)
{
    if (RECORDING || cine_camera_is_busy())
        return 0;
    FILE *f = FIO_CreateFile(log_file);
    if (!f)
        return 0;
    const int written = FIO_WriteFile(f, log_text, log_used);
    FIO_CloseFile(f);
    return written == log_used && FIO_GetFileSize_direct(log_file) == (uint32_t)log_used;
}

/* Gives the memory of the log back. */
static void free_log(void)
{
    log_waits = 0;
    free(log_text);
    log_text = 0;
}

#define TRIES_MOST 20

/* Saves the log of the last test, at each step of the task until the card has it. A clip is waited for however long, also one that only a wrong word of the
 * camera tells of: nobody stands still for it meanwhile. A card that is free and still refuses the log has 20 tries */
void cine_testkit_log_tick(void)
{
    if (!log_waits || RECORDING || cine_camera_is_busy() || (int)get_ms_clock() - log_tried < 1000)
        return;
    log_tried = get_ms_clock();
    const int saved = cine_testkit_log_save();
    if (!saved && (RECORDING || cine_camera_is_busy() || ++log_refused < TRIES_MOST))
        return;                     /* a clip that begins just now is no refusal */
    if (!saved)
        NotifyBox(5000, "The card took no log.");
    free_log();
}

/* ---- begin and end ---- */

/* Is the log of the last test saved, so that a new one may begin? It tries once more. Returns 0: no, and the user is told why. */
int cine_testkit_log_finish_last(void)
{
    if (!log_waits || cine_testkit_log_save())    /* a card that never takes it has an end in cine_testkit_log_tick() */
        return 1;
    NotifyBox(5000, "The last log is not saved yet.\n%s", cine_testkit_why_log_waits());
    return 0;
}

/* Begins an empty log. file: its place on the card. Returns 0: there is no memory for it. */
int cine_testkit_log_begin(const char *file)
{
    log_waits = 0;
    if (!log_text && !(log_text = malloc(LOG_BYTES)))
        return 0;
    log_file = file;
    log_used = 0;
    return 1;
}

/* Saves the log at the end of a test. When the card does not take it, cine_testkit_log_tick() tries again. */
void cine_testkit_log_end(void)
{
    log_waits = !cine_testkit_log_save();
    log_refused = 0;
    log_tried = get_ms_clock();
}

/* Gives the memory back, unless the log still waits for the card. */
void cine_testkit_log_free(void)
{
    if (!log_waits)
        free_log();                 /* else cine_testkit_log_tick() saves it later */
}
