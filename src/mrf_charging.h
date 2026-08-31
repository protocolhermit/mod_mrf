#ifndef MRF_CHARGING_H
#define MRF_CHARGING_H

#include <stddef.h>
#include "mod_mrf.h"

typedef struct {
    char header_name[64];
    char header_value[128];
} mrf_event_header_t;

typedef struct {
    mrf_event_header_t headers[16];
    size_t header_count;
} mrf_charging_event_data_t;

int mrf_charging_build_event_headers(const mrf_session_t *session, mrf_charging_event_data_t *out_data);
int mrf_charging_emit_event(const mrf_session_t *session);

#endif /* MRF_CHARGING_H */
