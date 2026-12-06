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
#include <stdlib.h>
#include <strings.h>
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

/* Value of "key=" in hay, where key must start the string or follow a char in bounds. */
static const char *find_key(const char *hay, const char *key, const char *bounds) {
    size_t klen = strlen(key);
    for (const char *p = hay; (p = strstr(p, key)) != NULL; p += klen) {
        if (p != hay && !strchr(bounds, p[-1])) continue;
        if (p[klen] == '=') return p + klen + 1;
    }
    return NULL;
}

/* Copy a header parameter value: optional leading quote, ends at quote, ';' or space. Truncates to len-1. */
static void copy_param(const char *hdr, const char *key, char *out, size_t len) {
    if (!out || len == 0) return;
    const char *v = find_key(hdr, key, "; ,\t");
    if (!v) return;
    if (*v == '"') v++;
    size_t n = strcspn(v, "\"; ");
    if (n > len - 1) n = len - 1;
    memcpy(out, v, n);
    out[n] = '\0';
}

int mrf_sip_parse_charging_vector(const char *header_val, char *out_icid, size_t icid_len, char *out_orig_ioi, size_t orig_len, char *out_term_ioi, size_t term_len) {
    if (out_icid && icid_len > 0) out_icid[0] = '\0';          /* always leave outputs defined */
    if (out_orig_ioi && orig_len > 0) out_orig_ioi[0] = '\0';
    if (out_term_ioi && term_len > 0) out_term_ioi[0] = '\0';
    if (!header_val) return -1;

    copy_param(header_val, "icid-value", out_icid, icid_len);
    copy_param(header_val, "orig-ioi", out_orig_ioi, orig_len);
    copy_param(header_val, "term-ioi", out_term_ioi, term_len);
    return 0;
}

/* Copy the next line (without CR/LF) into buf; returns 0 at end of input. */
static int next_line(const char **p, char *buf, size_t len) {
    if (!**p) return 0;
    size_t n = strcspn(*p, "\r\n");
    size_t c = n < len - 1 ? n : len - 1;
    memcpy(buf, *p, c);
    buf[c] = '\0';
    *p += n;
    *p += strspn(*p, "\r\n");
    return 1;
}

#define MRF_MAX_PT 16

/* Looks only at the first m=audio section. Picks AMR-WB, else AMR, else the first listed payload,
 * then reads that payload's own a=fmtp (octet-align, mode-set). -1 if there is no audio section. */
int mrf_sip_validate_sdp_amr(const char *sdp_body, mrf_codec_params_t *out_params) {
    if (!sdp_body || !out_params) return -1;
    memset(out_params, 0, sizeof(*out_params));

    int pts[MRF_MAX_PT], npt = 0, have_audio = 0, in_audio = 0;
    char names[MRF_MAX_PT][16] = {{0}};
    char line[256];

    for (const char *p = sdp_body; next_line(&p, line, sizeof(line)); ) {
        if (!strncmp(line, "m=", 2)) {
            if (have_audio) break;                       /* end of the first audio section */
            in_audio = !strncmp(line, "m=audio ", 8);
            if (!in_audio) continue;
            have_audio = 1;
            char *tok = line + 8;                        /* port proto pt pt ... */
            strsep(&tok, " "); strsep(&tok, " ");
            for (char *t; tok && (t = strsep(&tok, " ")) && npt < MRF_MAX_PT; )
                if (*t) pts[npt++] = atoi(t);
        } else if (in_audio && !strncmp(line, "a=rtpmap:", 9)) {
            int pt = atoi(line + 9);
            const char *enc = strchr(line, ' ');
            for (int k = 0; enc && k < npt; k++) {
                if (pts[k] != pt) continue;
                enc++;
                size_t n = strcspn(enc, "/ ");
                snprintf(names[k], sizeof(names[k]), "%.*s", (int)(n < 15 ? n : 15), enc);
            }
        }
    }
    if (!have_audio || npt == 0) return -1;

    int pick = 0;
    for (int k = 0; k < npt; k++) if (!strcasecmp(names[k], "AMR-WB")) { pick = k; goto chosen; }
    for (int k = 0; k < npt; k++) if (!strcasecmp(names[k], "AMR")) { pick = k; break; }
chosen:;
    int pt = pts[pick];
    out_params->payload_type = (uint32_t)pt;
    if (!strcasecmp(names[pick], "AMR-WB")) snprintf(out_params->codec_name, sizeof(out_params->codec_name), "AMR-WB");
    else if (!strcasecmp(names[pick], "AMR")) snprintf(out_params->codec_name, sizeof(out_params->codec_name), "AMR");
    else if (*names[pick]) snprintf(out_params->codec_name, sizeof(out_params->codec_name), "%s", names[pick]);
    else snprintf(out_params->codec_name, sizeof(out_params->codec_name), "%s",
                  pt == 0 ? "PCMU" : pt == 8 ? "PCMA" : pt == 9 ? "G722" : pt == 18 ? "G729" : "UNKNOWN");

    /* second pass: the chosen payload's fmtp inside the first audio section */
    in_audio = 0; have_audio = 0;
    for (const char *p = sdp_body; next_line(&p, line, sizeof(line)); ) {
        if (!strncmp(line, "m=", 2)) {
            if (have_audio) break;
            in_audio = have_audio = !strncmp(line, "m=audio ", 8);
        } else if (in_audio && !strncmp(line, "a=fmtp:", 7) && atoi(line + 7) == pt) {
            const char *params = strchr(line, ' ');
            if (!params) continue;
            const char *oa = strstr(params, "octet-align=");
            if (oa) out_params->octet_aligned = oa[12] == '1';
            const char *ms = strstr(params, "mode-set=");
            if (ms) {
                ms += 9;
                size_t n = strcspn(ms, "; \t");
                snprintf(out_params->mode_set, sizeof(out_params->mode_set), "%.*s",
                         (int)(n < sizeof(out_params->mode_set) - 1 ? n : sizeof(out_params->mode_set) - 1), ms);
            }
        }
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
    const char *v = find_key(uri, key, ":;?&");
    if (!v) return 1;
    size_t n = strcspn(v, stop);
    if (n >= out_len) return -1;
    memcpy(out, v, n);
    out[n] = '\0';
    return 0;
}

int mrf_csv_contains(const char *csv, const char *item, int icase) {
    if (!csv || !item || !*item) return 0;
    size_t ilen = strlen(item);
    for (const char *p = csv; *p; ) {
        p += strspn(p, " \t,");
        size_t n = strcspn(p, ", \t");
        if (n == ilen && (icase ? strncasecmp(p, item, n) : strncmp(p, item, n)) == 0) return 1;
        p += n;
    }
    return 0;
}
