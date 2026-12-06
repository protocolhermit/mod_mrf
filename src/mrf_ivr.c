#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "mrf_sip.h"
#include "mrf_ivr.h"

/* ponytail: no base-dir allowlist yet; add a configured sound root if files outside it must be blocked. */
static int play_path_ok(const char *p) {
    if (*p != '/' || strstr(p, "..")) return 0;
    for (; *p; p++) {
        unsigned char c = (unsigned char)*p;
        if (c < 0x21 || c == 0x7f || strchr("${}`\\\"'%", c)) return 0;
    }
    return 1;
}

int mrf_ivr_parse_uri(const char *uri, mrf_ivr_params_t *out_params) {
    if (!uri || !out_params) return -1;

    memset(out_params, 0, sizeof(*out_params));
    out_params->repeat_count = 1;

    if (strncmp(uri, "sip:annc@", 9) && strncmp(uri, "sip:dialog@", 11)) return -1;

    char raw[sizeof(out_params->file_path) + 8];
    if (mrf_uri_get_param(uri, "play", ";?&", raw, sizeof(raw)) != 0) return -1;
    const char *path = strncmp(raw, "file://", 7) == 0 ? raw + 7 : raw;   /* validate the path; keep the URI as given */
    if (!play_path_ok(path) || strlen(raw) >= sizeof(out_params->file_path)) return -1;
    strcpy(out_params->file_path, raw);

    char rep[32];
    int rr = mrf_uri_get_param(uri, "repeat", ";?&", rep, sizeof(rep));
    if (rr < 0) return -1;                            /* absurdly long number */
    if (rr == 0) {
        long n = strtol(rep, NULL, 10);               /* garbage/overflow -> clamped below */
        out_params->repeat_count = n < 1 ? 1 : n > MRF_IVR_MAX_REPEAT ? MRF_IVR_MAX_REPEAT : (int)n;
    }
    return 0;
}
