/* modules/cine/src/diagrams/cine_waveform_plan.c for its test, with a way in: the layer of a diagram on a display of any size. A camera has two
 * displays, but the next camera has others */
#include "../../src/diagrams/cine_waveform_plan.c"

void door_layer(uint32_t choice, uint16_t width, uint16_t height, uint16_t left, uint16_t right, uint32_t *layer)
{
    const struct display display = { width, height, left, right };
    const uint32_t type = CINE_CHOICE_TYPE(choice);
    if (type == CINE_VECTOR || type == CINE_CIE)
        make_vector_layer(choice, &display, layer);
    else
        make_waveform_layer(choice, &display, layer);
}
