/* Runs in the camera, for the logs of the self-tests (page Debug) and the Memory Check (page Cine): the number of this build, which stands in them, and why the card cannot take one now. */
#include "dryos.h"
#include "menu.h"
#include "property.h"
#include "version.h"
#include "cine_ml.h"
#include "cine_waveform.h"

/* Never 0. Another build, another firmware or other addresses give another number, and then the first step has to run again */
int cine_build_signature(void)
{
    const char *const names[] = { build_version, build_id, CINE_CAMERA, CINE_FIRMWARE };
    static const uint32_t memory[2] = CINE_MEMORY;
    uint32_t crc = cine_crc32_word_add(cine_crc32_word_add(0xFFFFFFFF, memory[0]), memory[1]);
    for (int i = 0; i < COUNT(names); i++)
        for (const char *p = names[i]; *p; p++)
            crc = cine_crc32_word_add(crc, (uint8_t)*p);
    return (int)(crc | 1);
}

/* Why the last log is not on the card yet. A word of the camera could be wrong and stay so: then this says which one it is */
const char *cine_testkit_why_log_waits(void)
{
    return RECORDING ? "The camera says that a clip is running." : cine_camera_is_busy() ? "The camera says that a clip begins or ends."
        : "The card does not take it.";
}
