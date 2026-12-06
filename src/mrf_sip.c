#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "mrf_sip.h"

int mrf_sip_parse_pa_identity(const char *header_val, char *out_identity, size_t max_len) {
    if (!header_val || !out_identity || max_len == 0) return -1;

    const char *start = strchr(header_val, '<');
    const char *end = strchr(header_val, '>');

    if (start && end && end > start) {
        size_t len = end - start - 1;
        if (len >= max_len) len = max_len - 1;
        strncpy(out_identity, start + 1, len);
        out_identity[len] = '\0';
        return 0;
    }

    strncpy(out_identity, header_val, max_len - 1);
    out_identity[max_len - 1] = '\0';
    return 0;
}

int mrf_sip_parse_charging_vector(const char *header_val, char *out_icid, size_t icid_len, char *out_orig_ioi, size_t orig_len, char *out_term_ioi, size_t term_len) {
    if (!header_val) return -1;

    if (out_icid && icid_len > 0) out_icid[0] = '\0';
    if (out_orig_ioi && orig_len > 0) out_orig_ioi[0] = '\0';
    if (out_term_ioi && term_len > 0) out_term_ioi[0] = '\0';

    const char *icid_ptr = strstr(header_val, "icid-value=");
    if (icid_ptr && out_icid && icid_len > 0) {
        icid_ptr += strlen("icid-value=");
        if (*icid_ptr == '"') icid_ptr++;
        size_t idx = 0;
        while (*icid_ptr && *icid_ptr != '"' && *icid_ptr != ';' && *icid_ptr != ' ' && idx < icid_len - 1) {
            out_icid[idx++] = *icid_ptr++;
        }
        out_icid[idx] = '\0';
    }

    const char *orig_ptr = strstr(header_val, "orig-ioi=");
    if (orig_ptr && out_orig_ioi && orig_len > 0) {
        orig_ptr += strlen("orig-ioi=");
        if (*orig_ptr == '"') orig_ptr++;
        size_t idx = 0;
        while (*orig_ptr && *orig_ptr != '"' && *orig_ptr != ';' && *orig_ptr != ' ' && idx < orig_len - 1) {
            out_orig_ioi[idx++] = *orig_ptr++;
        }
        out_orig_ioi[idx] = '\0';
    }

    const char *term_ptr = strstr(header_val, "term-ioi=");
    if (term_ptr && out_term_ioi && term_len > 0) {
        term_ptr += strlen("term-ioi=");
        if (*term_ptr == '"') term_ptr++;
        size_t idx = 0;
        while (*term_ptr && *term_ptr != '"' && *term_ptr != ';' && *term_ptr != ' ' && idx < term_len - 1) {
            out_term_ioi[idx++] = *term_ptr++;
        }
        out_term_ioi[idx] = '\0';
    }

    return 0;
}

int mrf_sip_validate_sdp_amr(const char *sdp_body, mrf_codec_params_t *out_params) {
    if (!sdp_body || !out_params) return -1;

    memset(out_params, 0, sizeof(mrf_codec_params_t));

    if (strstr(sdp_body, "AMR-WB") || strstr(sdp_body, "amr-wb")) {
        strncpy(out_params->codec_name, "AMR-WB", sizeof(out_params->codec_name) - 1);
    } else if (strstr(sdp_body, "AMR") || strstr(sdp_body, "amr")) {
        strncpy(out_params->codec_name, "AMR", sizeof(out_params->codec_name) - 1);
    } else {
        strncpy(out_params->codec_name, "PCMU", sizeof(out_params->codec_name) - 1);
    }

    if (strstr(sdp_body, "octet-align=1")) {
        out_params->octet_aligned = 1;
    } else {
        out_params->octet_aligned = 0;
    }

    const char *mode_ptr = strstr(sdp_body, "mode-set=");
    if (mode_ptr) {
        mode_ptr += strlen("mode-set=");
        size_t idx = 0;
        while (*mode_ptr && *mode_ptr != ';' && *mode_ptr != '\r' && *mode_ptr != '\n' && idx < sizeof(out_params->mode_set) - 1) {
            out_params->mode_set[idx++] = *mode_ptr++;
        }
        out_params->mode_set[idx] = '\0';
    }

    return 0;
}

int mrf_sip_build_req_uri(const char *user, const char *host, const char *params, char *out, size_t out_len) {
    if (!user || !*user || !host || !*host || !out || out_len == 0) return -1;
    if (params && *params == ';') params++;
    int n = (params && *params) ? snprintf(out, out_len, "sip:%s@%s;%s", user, host, params)
                                : snprintf(out, out_len, "sip:%s@%s", user, host);
    return (n < 0 || (size_t)n >= out_len) ? -1 : 0;
}

int mrf_uri_get_param(const char *uri, const char *key, const char *stop, char *out, size_t out_len) {
    if (!uri || !key || !out || out_len == 0) return -1;
    size_t klen = strlen(key);
    for (const char *p = uri; (p = strstr(p, key)) != NULL; p += klen) {
        if (p != uri && !strchr(":;?&", p[-1])) continue;
        if (p[klen] != '=') continue;
        const char *v = p + klen + 1;
        size_t n = strcspn(v, stop);
        if (n >= out_len) return -1;
        memcpy(out, v, n);
        out[n] = '\0';
        return 0;
    }
    return 1;
}
