#ifndef MRF_CHARGING_H
#define MRF_CHARGING_H

#include <stddef.h>
#include "mod_mrf.h"

typedef struct {
    char header_name[64];
    char header_value[128];
} mrf_event_header_t;

#define MRF_MAX_EVENT_HEADERS 12   /* build_event_headers adds 10; the rest is headroom */

typedef struct {
    mrf_event_header_t headers[MRF_MAX_EVENT_HEADERS];
    size_t header_count;
} mrf_charging_event_data_t;

int mrf_charging_build_event_headers(const mrf_session_t *session, mrf_charging_event_data_t *out_data);
int mrf_charging_emit_event(const mrf_session_t *session);

#endif /* MRF_CHARGING_H */
