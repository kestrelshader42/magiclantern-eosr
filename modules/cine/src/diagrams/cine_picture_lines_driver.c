/* Lines of the picture in playback, copied by the unit of the chip that copies in memory. For cine_playback.c. */
#include "dryos.h"
#include "cine_ml.h"
#include "cine_waveform.h"

/* The processor cannot read the memory where Canon keeps the picture of playback. Canon's function copies from there, on the channel that it has
 * for copies in memory, and waits for it. Its buffer functions take care of the cache. A place that no memory has stops the camera, so
 * cine_playback.c looks at it first, and here only a buffer in memory that is in use is given to it */
#define COPY_USE 5              /* Canon's number for copies in memory, */
#define COPY_CHANNEL 1          /* and the channel that it has for them */
#define COPY_MODE 2
#define COPY_RECORD_BYTES 0x20  /* of Canon's record of a channel; +0x10: not 0 when it can be used */

/* Brings a piece of the picture in playback into memory that the processor can read. It waits until the copy is done. cine_playback.c calls it
 * through cine_canon.still_line, for one line at a time.
 * low, high: where the piece begins in Canon's picture memory, as two words. bytes: how long it is, a multiple of 32 and at most CINE_STILL_BYTES.
 * Returns the copy, which is good until the next call. 0: there is no memory for it, Canon's channel cannot be used, or Canon has refused. */
uint32_t *cine_picture_lines_copy(uint32_t low, uint32_t high, uint32_t bytes)
{
    static uint8_t *memory;     /* taken with the first picture, and kept */
    uint32_t bus[2] = { 0, 0 };
    if (!memory)
        memory = malloc(CINE_STILL_BYTES + 128);
    if (!memory || bytes > CINE_STILL_BYTES || ((uint32_t (*)(uint32_t))CINE_FN_COPY_CHANNEL)(COPY_USE) != COPY_CHANNEL
        || !cine_canon.read(CINE_COPY_CHANNELS + COPY_CHANNEL * COPY_RECORD_BYTES + 0x10))
        return 0;
    const uint32_t line = ((uint32_t)memory + 63) & ~63;    /* nothing else shares a line of the cache with it */
    if (((int (*)(uint32_t *, uint32_t, uint32_t, uint32_t, uint32_t))CINE_FN_MAP_BUFFER)(bus, line, bytes, 1, 1))
        return 0;
    int refused = bus[1] < 1 || bus[1] > 5 || ((int (*)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t))CINE_FN_COPY)
        (bus[0], bus[1], low, high, bytes, COPY_CHANNEL, COPY_MODE);
    refused |= ((int (*)(uint32_t, uint32_t, uint32_t, uint32_t))CINE_FN_UNMAP_BUFFER)(line, bytes, 1, 1);
    return refused ? 0 : (uint32_t *)line;
}
