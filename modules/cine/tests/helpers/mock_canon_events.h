// Where cine_dialog_canon_api.c sends buttons and touches from the quick row.
#ifndef CINE_MOCK_CANON_EVENTS_H
#define CINE_MOCK_CANON_EVENTS_H

#include <gmock/gmock.h>

extern "C" {
#include "cine_waveform.h"
#include "cine_menu_canon_api.h"
}

class CanonEvents {
public:
    MOCK_METHOD(void, handle, (const uint32_t *slot));  // now, by Canon's own function for events
    MOCK_METHOD(void, post, (uint32_t event_class, uint32_t code, uint32_t a, uint32_t b));  // at the end of Canon's list

    CanonEvents() { now = this; }
    ~CanonEvents() { now = nullptr; }
    inline static CanonEvents *now;
};

extern "C" {
void cine_event_deliver(const uint32_t *slot) { CanonEvents::now->handle(slot); }
void gui_enqueue_message(uint32_t event_class, uint32_t code, uint32_t a, uint32_t b)
{
    CanonEvents::now->post(event_class, code, a, b);
}
}

#endif
