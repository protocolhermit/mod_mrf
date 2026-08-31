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

    return 0;
}
