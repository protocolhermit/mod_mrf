/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * mod_mrf - IMS Media Resource Function (MRFC/MRFP) module for FreeSWITCH
 * Copyright (C) 2026 Protocol Hermit <protocolhermit@gmail.com>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#include <stdio.h>
#include <string.h>
#include "mrf_charging.h"

/* Returns -1 (and adds nothing) when the header list is full. */
static int add_header(mrf_charging_event_data_t *data, const char *name, const char *val) {
    if (data->header_count >= MRF_MAX_EVENT_HEADERS) return -1;
    mrf_event_header_t *h = &data->headers[data->header_count++];
    snprintf(h->header_name, sizeof(h->header_name), "%s", name ? name : "");
    snprintf(h->header_value, sizeof(h->header_value), "%s", val ? val : "");
    return 0;
}

int mrf_charging_build_event_headers(const mrf_session_t *session, mrf_charging_event_data_t *out_data, const char *event_type) {
    if (!session || !out_data || !event_type) return -1;

    memset(out_data, 0, sizeof(mrf_charging_event_data_t));
    int rc = 0;

    /* Event-Name / Event-Subclass come from switch_event_create_subclass; do not add them again. */
    rc |= add_header(out_data, "P-Asserted-Identity", session->pa_identity);
    rc |= add_header(out_data, "P-Charging-Vector-ICID", session->icid);
    rc |= add_header(out_data, "P-Charging-Vector-Orig-IOI", session->orig_ioi);
    rc |= add_header(out_data, "P-Charging-Vector-Term-IOI", session->term_ioi);
    rc |= add_header(out_data, "MRF-Service-Type", session->service_type == MRF_SERVICE_IVR ? "IVR" : session->service_type == MRF_SERVICE_CONFERENCE ? "CONFERENCE" : "UNKNOWN");
    rc |= add_header(out_data, "MRF-Resource-URI", session->resource_uri);
    rc |= add_header(out_data, "MRF-Audio-Codec", session->codec_params.codec_name);

    char time_buf[64];
    snprintf(time_buf, sizeof(time_buf), "%lld", (long long)session->start_time);
    rc |= add_header(out_data, "MRF-Start-Time", time_buf);

    snprintf(time_buf, sizeof(time_buf), "%lld", (long long)session->end_time);
    rc |= add_header(out_data, "MRF-End-Time", time_buf);

    long long duration_sec = (session->end_time - session->start_time) / 1000000;
    if (duration_sec < 0) duration_sec = 0;
    snprintf(time_buf, sizeof(time_buf), "%lld", duration_sec);
    rc |= add_header(out_data, "MRF-Duration-Sec", time_buf);
    rc |= add_header(out_data, "MRF-Result", session->outcome == MRF_RESULT_OK ? "OK" : "FAILED");
    rc |= add_header(out_data, "MRF-Event-Type", event_type);

    return rc ? -1 : 0;
}

int mrf_charging_emit_event(const mrf_session_t *session, const char *event_type) {
    if (!session || !event_type) return -1;

#if __has_include(<switch.h>)
    switch_event_t *event = NULL;
    if (switch_event_create_subclass(&event, SWITCH_EVENT_CUSTOM, MRF_EVENT_CHARGING) == SWITCH_STATUS_SUCCESS) {
        mrf_charging_event_data_t data;
        if (mrf_charging_build_event_headers(session, &data, event_type) != 0) {
            switch_event_destroy(&event);
            return -1;
        }
        for (size_t i = 0; i < data.header_count; i++) {
            switch_event_add_header_string(event, SWITCH_STACK_BOTTOM, data.headers[i].header_name, data.headers[i].header_value);
        }
        switch_event_fire(&event);
        return 0;
    }
#else
    mrf_charging_event_data_t data;
    if (mrf_charging_build_event_headers(session, &data, event_type) != 0) return -1;
    printf("DEBUG: Emitted %s %s charging event for ICID: %s\n", event_type, MRF_EVENT_CHARGING, session->icid ? session->icid : "none");
    return 0;
#endif

    return -1;
}
