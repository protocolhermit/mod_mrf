#include <stdio.h>
#include <string.h>
#include "mrf_charging.h"

static void add_header(mrf_charging_event_data_t *data, const char *name, const char *val) {
    if (data->header_count < 16) {
        snprintf(data->headers[data->header_count].header_name, sizeof(data->headers[data->header_count].header_name), "%s", name ? name : "");
        snprintf(data->headers[data->header_count].header_value, sizeof(data->headers[data->header_count].header_value), "%s", val ? val : "");
        data->header_count++;
    }
}

int mrf_charging_build_event_headers(const mrf_session_t *session, mrf_charging_event_data_t *out_data) {
    if (!session || !out_data) return -1;

    memset(out_data, 0, sizeof(mrf_charging_event_data_t));

    add_header(out_data, "Event-Name", "CUSTOM");
    add_header(out_data, "Event-Subclass", MRF_EVENT_CHARGING);
    add_header(out_data, "P-Asserted-Identity", session->pa_identity);
    add_header(out_data, "P-Charging-Vector-ICID", session->icid);
    add_header(out_data, "P-Charging-Vector-Orig-IOI", session->orig_ioi);
    add_header(out_data, "P-Charging-Vector-Term-IOI", session->term_ioi);
    add_header(out_data, "MRF-Service-Type", session->service_type == MRF_SERVICE_IVR ? "IVR" : session->service_type == MRF_SERVICE_CONFERENCE ? "CONFERENCE" : "UNKNOWN");
    add_header(out_data, "MRF-Resource-URI", session->resource_uri);
    add_header(out_data, "MRF-Audio-Codec", session->codec_params.codec_name);

    char time_buf[64];
    snprintf(time_buf, sizeof(time_buf), "%lld", (long long)session->start_time);
    add_header(out_data, "MRF-Start-Time", time_buf);

    snprintf(time_buf, sizeof(time_buf), "%lld", (long long)session->end_time);
    add_header(out_data, "MRF-End-Time", time_buf);

    long long duration_sec = (session->end_time - session->start_time) / 1000000;
    if (duration_sec < 0) duration_sec = 0;
    snprintf(time_buf, sizeof(time_buf), "%lld", duration_sec);
    add_header(out_data, "MRF-Duration-Sec", time_buf);

    return 0;
}

int mrf_charging_emit_event(const mrf_session_t *session) {
    if (!session) return -1;

#if __has_include(<switch.h>)
    switch_event_t *event = NULL;
    if (switch_event_create_subclass(&event, SWITCH_EVENT_CUSTOM, MRF_EVENT_CHARGING) == SWITCH_STATUS_SUCCESS) {
        mrf_charging_event_data_t data;
        mrf_charging_build_event_headers(session, &data);
        for (size_t i = 0; i < data.header_count; i++) {
            switch_event_add_header_string(event, SWITCH_STACK_BOTTOM, data.headers[i].header_name, data.headers[i].header_value);
        }
        switch_event_fire(&event);
        return 0;
    }
#else
    mrf_charging_event_data_t data;
    mrf_charging_build_event_headers(session, &data);
    printf("DEBUG: Emitted %s charging event for ICID: %s\n", MRF_EVENT_CHARGING, session->icid ? session->icid : "none");
    return 0;
#endif

    return -1;
}
