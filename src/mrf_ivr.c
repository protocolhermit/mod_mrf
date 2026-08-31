#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "mrf_ivr.h"

int mrf_ivr_parse_uri(const char *uri, mrf_ivr_params_t *out_params) {
    if (!uri || !out_params) return -1;

    memset(out_params, 0, sizeof(mrf_ivr_params_t));
    out_params->repeat_count = 1;

    if (!strstr(uri, "sip:annc@") && !strstr(uri, "sip:dialog@")) {
        return -1;
    }

    const char *play_ptr = strstr(uri, "play=");
    if (play_ptr) {
        play_ptr += strlen("play=");
        size_t idx = 0;
        while (*play_ptr && *play_ptr != ';' && *play_ptr != '?' && *play_ptr != '&' && idx < sizeof(out_params->file_path) - 1) {
            out_params->file_path[idx++] = *play_ptr++;
        }
        out_params->file_path[idx] = '\0';
    }

    const char *repeat_ptr = strstr(uri, "repeat=");
    if (repeat_ptr) {
        repeat_ptr += strlen("repeat=");
        out_params->repeat_count = atoi(repeat_ptr);
        if (out_params->repeat_count <= 0) out_params->repeat_count = 1;
    }

    return 0;
}
