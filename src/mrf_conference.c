#include <stdio.h>
#include <string.h>
#include "mrf_conference.h"

int mrf_conf_parse_uri(const char *uri, mrf_conf_params_t *out_params) {
    if (!uri || !out_params) return -1;

    memset(out_params, 0, sizeof(mrf_conf_params_t));
    strncpy(out_params->profile_name, "default", sizeof(out_params->profile_name) - 1);

    const char *prof_ptr = strstr(uri, "profile=");
    if (prof_ptr) {
        prof_ptr += strlen("profile=");
        size_t idx = 0;
        while (*prof_ptr && *prof_ptr != ';' && *prof_ptr != '?' && *prof_ptr != '&' && idx < sizeof(out_params->profile_name) - 1) {
            out_params->profile_name[idx++] = *prof_ptr++;
        }
        out_params->profile_name[idx] = '\0';
    }

    const char *conf_ptr = strstr(uri, "conf=");
    if (conf_ptr) {
        conf_ptr += strlen("conf=");
        size_t idx = 0;
        while (*conf_ptr && *conf_ptr != ';' && *conf_ptr != '@' && *conf_ptr != '?' && idx < sizeof(out_params->room_id) - 1) {
            out_params->room_id[idx++] = *conf_ptr++;
        }
        out_params->room_id[idx] = '\0';
        return 0;
    }

    if (strstr(uri, "sip:conf@")) {
        strncpy(out_params->room_id, "default_room", sizeof(out_params->room_id) - 1);
        return 0;
    }

    return -1;
}
