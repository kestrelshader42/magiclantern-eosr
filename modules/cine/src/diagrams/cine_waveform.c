/* Around the camera's own waveform (cine_waveform.h): may a diagram be over the picture now, and if not, why; what Canon says about the picture.
 * Reads only words of Canon's. The unit itself: cine_waveform_driver.c. */
#include "cine_waveform_inside.h"

/* The sentence for the user that says why there is no diagram. The page Cine shows it, and the log has it too.
 * why: a number of enum cine_why. Returns "" when nothing is in the way, and for a number that is not known. */
const char *cine_reason_text(uint32_t why)
{
    static const char *const texts[CINE_WHYS] = {
        [CINE_FINE]           = "",
        [CINE_NOT_WANTED]     = "It is off.",
        [CINE_NEXT_LIVE_VIEW] = "Starts when you close the menu.",
        [CINE_PHOTO]          = "Movie mode only.",
        [CINE_CABLE]          = "Not while an HDMI cable is in use.",
        [CINE_HOT]            = "Canon warns of heat: starts again when it is over.",
        [CINE_CANON_ERROR]    = "Canon shows an error.",
        [CINE_MAGNIFIED]      = "Not while the picture is magnified.",
        [CINE_COVERED]        = "Something stands over the picture.",
        [CINE_CLIP_FIRST]     = "The recording needs the memory: back after the clip.",
        [CINE_OTHER_PICTURE]  = "Not with this kind of live picture.",
        [CINE_OTHER_SIZE]     = "Not with this movie size.",
        [CINE_HDR]            = "Not in HDR movie.",
        [CINE_NO_POWER]       = "This movie mode leaves the unit without power.",
        [CINE_BUSY]           = "The camera was busy. Open and close this menu.",
        [CINE_OTHER_PROGRAM]  = "Canon's program is not the known one.",
        [CINE_NO_PATCH]       = "Canon's program could not be changed. Off and On tries again.",
        [CINE_NO_RIGHT]       = "No right to write into memory: asked again.",
        [CINE_NO_START]       = "The unit did not come free: tried again.",
        [CINE_NO_MAP]         = "The unit counts nothing: tried again.",
        [CINE_NO_LAYER]       = "Canon's display refused it: tried again.",
        [CINE_MEMORY_NOT_SEEN] = "First run Memory Check on this page: it watches the memory.",
        [CINE_MEMORY_TAKEN]   = "The camera uses the memory of the diagrams.",
        [CINE_NO_READ]        = "The display has no right to read the diagram.",
        [CINE_NO_COUNT]       = "Canon counts no histogram at the moment.",
        [CINE_NO_PICTURE]     = "No live picture to count at the moment.",
        [CINE_OTHER_COLORS]   = "Not with these colors of the movie.",
        [CINE_NO_MEMORY]      = "Not enough free memory.",
    };
    return why < CINE_WHYS ? texts[why] : "";
}

/* Which diagram is over the live picture now? The quick row asks this to move it with a finger, and the markers to show which part of the picture
 * Spot and Select Line count. 0: none. */
const struct cine_plan *cine_displayed_plan(void)
{
    return cine_drawn.shown ? &cine_drawn.plan : cine_waveform_state.shown ? &cine_waveform_state.plan : 0;
}

/* ---- looking ---- */

/* CINE_OVER: what stands over the live picture without closing it */
#define OVER_QUICK_CONTROL 3u
#define OVER_MESSAGE 61u

#define BUFFER_MOST 75u     /* percent */

/* The clip goes before the diagram. When the camera cannot write fast enough its memory for the clip fills up, and full it ends the
 * clip. From this level on the diagram is off, until the clip is over: with each new decision it would only come and go */
static uint32_t watch_clip_memory(void)
{
    if (!word(CINE_CLIP))
        return cine_waveform_state.clip_first = cine_waveform_state.in_clip = 0;
    const uint32_t recorder = word(CINE_RECORDER);
    const uint32_t clip = cine_pointer_is_valid(recorder, CINE_RECORDER_CLIP + 4u) ? word(recorder + CINE_RECORDER_CLIP) : 0;
    const uint32_t used = cine_pointer_is_valid(clip, CINE_CLIP_BUFFER + 4u) ? word(clip + CINE_CLIP_BUFFER) : 0;
    if (!cine_waveform_state.in_clip || used > cine_waveform_state.clip_most)
        cine_waveform_state.clip_most = used;
    cine_waveform_state.in_clip = 1;
    cine_waveform_state.clip_now = used;
    if (used > BUFFER_MOST)
        cine_waveform_state.clip_first = 1;
    return cine_waveform_state.clip_first;
}

/* May a diagram be over the live picture now? Our task asks this at each tick, and the self-test uses it to see whether the live view is free.
 * camera: what Magic Lantern knows about the camera. Returns CINE_FINE, or the first thing that is in the way. */
uint32_t cine_view_check(const struct cine_camera *camera)
{
    const uint32_t over = word(CINE_OVER), clip_first = watch_clip_memory();
    if (!camera->movie)
        return CINE_PHOTO;
    if (cine_has_external_display())
        return CINE_CABLE;
    if (word(CINE_HEAT))
        return CINE_HOT;
    if (word(CINE_ERROR))
        return CINE_CANON_ERROR;
    if (!camera->live)
        return CINE_COVERED;
    if (word(CINE_MAGNIFY) != 1u)
        return CINE_MAGNIFIED;
    if (!camera->idle || over == OVER_QUICK_CONTROL || over == OVER_MESSAGE)
        return CINE_COVERED;
    return clip_first ? CINE_CLIP_FIRST : CINE_FINE;
}

/* Does the camera record, take a photo or write one? Then the live view is not stopped and no log is written. 1: yes. */
uint32_t cine_camera_is_busy(void)
{
    return word(CINE_CLIP) || word(CINE_PHOTO_JOB) || word(CINE_PHOTO_JOB + 4u);
}

/* The unit hangs on one of Canon's two ways from the chip to the display. On the other one Canon asks no hook and counts no pictures
 * here: so the live view is seen, and the count stands still */
uint32_t cine_view_other_way_check(uint32_t live)
{
    cine_waveform_state.still = live && cine_waveform_state.pictures == cine_waveform_state.still_at ? cine_waveform_state.still + 1u : 0;
    cine_waveform_state.still_at = cine_waveform_state.pictures;
    return cine_waveform_state.still >= SECOND;
}

/* Canon's words about the picture on this display. A wrong pointer: nothing is known, and the scale has percent and no lines for levels.
 * The level of a zebra depends on the range of the picture, so without that it is not known either */
void cine_picture_read(uint32_t display, struct cine_picture *picture)
{
    const uint32_t record = word(CINE_DISPLAY_RECORD), at = record + CINE_RECORD_LIVE + display * CINE_RECORD_BYTES;
    const uint32_t settings = word(CINE_CANON_SETTINGS);
    const uint32_t known = cine_pointer_is_valid(record, CINE_RECORD_LIVE + 2u * CINE_RECORD_BYTES);
    picture->known = known;
    picture->matrix = known ? word(at) : 0;
    picture->range = known ? word(at + 4u) : 0;
    picture->curve = known ? word(at + 12u) : 0;
    picture->highest = known ? word(at + 20u) & 0xFFFFu : 0;
    picture->zebra_known = known && cine_pointer_is_valid(settings, CINE_CANON_SETTINGS_ZEBRA + 16u);
    for (uint32_t i = 0; i < LENGTH(picture->zebra); i++)
        picture->zebra[i] = picture->zebra_known ? word(settings + CINE_CANON_SETTINGS_ZEBRA + 4u * i) : 0;
}
