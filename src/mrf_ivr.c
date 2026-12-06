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
#include <ctype.h>
#include "mrf_sip.h"
#include "mrf_ivr.h"

static int rel_path_ok(const char *p) {
    if (!*p || *p == '/') return 0;
    for (const char *seg = p; ; ) {
        size_t n = strcspn(seg, "/");
        if (n == 0 || (n == 1 && seg[0] == '.') || (n == 2 && seg[0] == '.' && seg[1] == '.')) return 0;
        seg += n;
        if (!*seg) break;
        seg++;
        if (!*seg) return 0;                                  /* trailing '/' */
    }
    for (; *p; p++)
        if (!isalnum((unsigned char)*p) && !strchr("._+@,~-/", *p)) return 0;
    return 1;
}

int mrf_ivr_path_allowed(const char *path, const char *root) {
    if (!path || !root || !*root) return 0;
    size_t n = strlen(root);
    while (n > 1 && root[n - 1] == '/') n--;                 /* ignore trailing slashes on root */
    return strncmp(path, root, n) == 0 && path[n] == '/';    /* whole-directory match, not a name prefix */
}

int mrf_ivr_resolve(const char *root, const char *rel, char *out, size_t out_len) {
    if (!root || *root != '/' || !rel || !*rel || *rel == '/' || !out || out_len == 0) return -1;
    size_t n = strlen(root);
    while (n > 1 && root[n - 1] == '/') n--;
    int w = snprintf(out, out_len, "%.*s/%s", (int)n, root, rel);
    return (w < 0 || (size_t)w >= out_len) ? -1 : 0;
}

/* Percent-decode s in place (once). -1 on a malformed escape or an escaped NUL. */
static int pct_decode(char *s) {
    char *w = s;
    for (const char *r = s; *r; r++) {
        if (*r != '%') { *w++ = *r; continue; }
        if (!isxdigit((unsigned char)r[1]) || !isxdigit((unsigned char)r[2])) return -1;
        char hex[3] = { r[1], r[2], 0 };
        long v = strtol(hex, NULL, 16);
        if (v == 0) return -1;
        *w++ = (char)v;
        r += 2;
    }
    *w = '\0';
    return 0;
}

/* Returns the position of "://" if s starts with a URI scheme (letter, then letters/digits/+.-_), else NULL. */
static const char *scheme_end(const char *s) {
    if (!isalpha((unsigned char)*s)) return NULL;
    const char *p = s;
    while (isalnum((unsigned char)*p) || strchr("+._-", *p)) p++;
    return strncmp(p, "://", 3) == 0 ? p : NULL;
}

int mrf_ivr_scheme_allowed(const char *scheme, const char *allowlist) {
    if (!allowlist || !*allowlist) return 1;
    return mrf_csv_contains(allowlist, scheme, 1);
}

int mrf_ivr_parse_uri(const char *uri, mrf_ivr_params_t *out_params) {
    if (!uri || !out_params) return -1;

    memset(out_params, 0, sizeof(*out_params));
    out_params->repeat_count = 1;

    if (strncmp(uri, "sip:annc@", 9) && strncmp(uri, "sip:dialog@", 11)) return -1;

    char *v = out_params->file_path;
    if (mrf_uri_get_param(uri, "play", ";?", v, sizeof(out_params->file_path)) != 0 || !*v) goto bad;
    if (pct_decode(v) != 0 || !*v) goto bad;                /* SIP-escaped value; screened after decoding */
    for (const char *c = v; *c; c++)                        /* whitespace/control and variable/API injection characters */
        if ((unsigned char)*c < 0x21 || *c == 0x7f || strchr("${}`'\"\\", *c)) goto bad;

    const char *se = scheme_end(v);
    if (!se) {
        if (!rel_path_ok(v)) goto bad;                       /* plain relative file */
        out_params->kind = MRF_PLAY_FILE_REL;
    } else {
        size_t sl = (size_t)(se - v);
        if (sl >= sizeof(out_params->scheme) || !se[3]) goto bad;   /* long scheme / empty value */
        for (size_t i = 0; i < sl; i++) out_params->scheme[i] = (char)tolower((unsigned char)v[i]);
        if (!strcmp(out_params->scheme, "file")) {
            const char *abs = se + 3;
            if (*abs != '/' || !rel_path_ok(abs + 1)) goto bad;     /* absolute path, same segment rules */
            memmove(v, abs, strlen(abs) + 1);
            out_params->kind = MRF_PLAY_FILE_ABS;
        } else {
            out_params->kind = MRF_PLAY_STREAM;
        }
    }

    char rep[32];
    int rr = mrf_uri_get_param(uri, "repeat", ";?&", rep, sizeof(rep));
    if (rr < 0) goto bad;                                    /* absurdly long number */
    if (rr == 0) {
        long n = strtol(rep, NULL, 10);                      /* garbage/overflow -> clamped below */
        out_params->repeat_count = n < 1 ? 1 : n > MRF_IVR_MAX_REPEAT ? MRF_IVR_MAX_REPEAT : (int)n;
    }
    return 0;
bad:
    memset(out_params, 0, sizeof(*out_params));
    out_params->repeat_count = 1;
    return -1;
}
