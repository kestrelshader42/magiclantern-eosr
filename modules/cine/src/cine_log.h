/* What these tools did, for a report about a camera: Debug > Debug logs writes it into ML/LOGS/DEBUG.LOG (cine_log.c) */
#ifndef _cine_log_h_
#define _cine_log_h_

#include <stdint.h>

/* What the task of the driver knows and what stands in no other header (cine_waveform_task.c) */
struct cine_told
{
    uint32_t level, choice, ready, drawn;       /* off, open, seen; the diagram; only ready for a clip; drawn by the processor */
    uint32_t changed, change_why, stops;        /* Canon's program for the unit: changed, or why not; stops of the live view for that */
    uint32_t refused, address;                  /* the last change that Magic Lantern refused: step, place, number of the error */
    int error;
    uint32_t playback, menu;                    /* Canon's functions for playback and for its menu are the known ones */
    uint32_t wanted[4], in[4], why[4];          /* changes for false color, markers, and two for the entry in Canon's menu */
};
void cine_waveform_report(struct cine_told *to);

/* One line. Nothing happens while Debug logs is off */
void cine_log_write(const char *format, ...) __attribute__((format(printf, 1, 2)));
/* At each tick of the driver's task: a line for all that has changed since the last look */
void cine_log_tick(void);

#endif
