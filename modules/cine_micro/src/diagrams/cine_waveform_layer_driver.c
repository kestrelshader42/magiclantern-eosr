/* The layer of the display on which a diagram stands: Canon has it for this and does not use it. All diagrams come here, those of the unit and those that
 * the processor draws. See cine_waveform.h. */
#include "cine_waveform_inside.h"

#define LAYER 0x20u
#define WHO 0x3E6u      /* our number among those who hide a layer: Canon shows a layer again only when nobody hides it */

/* 1: Canon has refused it */
uint32_t cine_layer_prepare(uint32_t display, const struct cine_plan *plan)
{
    return cine_canon.colour(plan->colour) || cine_canon.opacity(display, plan->opacity);
}

/* Takes the diagram off a display. The layer stays as it is, it is only not seen.
 * display: 0 rear screen, 1 viewfinder. */
void cine_layer_hide(uint32_t display)
{
    cine_canon.hide[display](WHO, LAYER, 0, 0);
    cine_waveform_state.hidden[display] = 1;
}

/* Puts a map on the display that the plan is for, at the place where the user wants it. Call it for each new map, and also when only the place has
 * changed.
 * plan: gets the place and the address of the map. map: number of the map.
 * Returns 1: Canon has refused it. 0: it is seen. The map is noted in cine_waveform_state.last, so nobody writes into it as long as it may be on
 * the display. */
uint32_t cine_layer_show(struct cine_plan *plan, uint32_t map)
{
    const uint32_t display = plan->layer[CINE_LAYER_DISPLAY];
    uint32_t to[2];
    cine_plan_corner(plan, to);
    plan->layer[CINE_LAYER_X] = to[0];
    plan->layer[CINE_LAYER_Y] = to[1];
    plan->layer[CINE_LAYER_LOW] = MAP_LOW(map);
    plan->layer[CINE_LAYER_HIGH] = MAP_HIGH;
    if (cine_canon.show(plan->layer))
        return 1;
    if (cine_waveform_state.hidden[display])
        cine_canon.unhide[display](WHO, LAYER, 0, 0);     /* after the new map, or the old one is seen for a moment */
    cine_waveform_state.hidden[display] = 0;
    cine_waveform_state.last[display] = map;
    return 0;
}

/* Where the processor finds a map, to read it or to draw into it. map: its number, 0 to CINE_MAPS_MANY - 1. This memory is not cached, so each
 * access is slow. */
volatile uint32_t *cine_map_address(uint32_t map)
{
    return cine_canon.map(MAP_LOW(map));
}
