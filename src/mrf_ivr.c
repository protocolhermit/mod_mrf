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

int mrf_ivr_parse_uri(const char *uri, mrf_ivr_params_t *out_params) {
    if (!uri || !out_params) return -1;

    memset(out_params, 0, sizeof(*out_params));
    out_params->repeat_count = 1;

    if (strncmp(uri, "sip:annc@", 9) && strncmp(uri, "sip:dialog@", 11)) return -1;

    if (mrf_uri_get_param(uri, "play", ";?&", out_params->file_path, sizeof(out_params->file_path)) != 0) return -1;
    if (!rel_path_ok(out_params->file_path)) { out_params->file_path[0] = '\0'; return -1; }

    char rep[32];
    int rr = mrf_uri_get_param(uri, "repeat", ";?&", rep, sizeof(rep));
    if (rr < 0) return -1;                            /* absurdly long number */
    if (rr == 0) {
        long n = strtol(rep, NULL, 10);               /* garbage/overflow -> clamped below */
        out_params->repeat_count = n < 1 ? 1 : n > MRF_IVR_MAX_REPEAT ? MRF_IVR_MAX_REPEAT : (int)n;
    }
    return 0;
}
