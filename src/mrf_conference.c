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
#include "mrf_sip.h"
#include "mrf_conference.h"

/* Only [A-Za-z0-9_-]: blocks the conference app's "+pin+flags{...}" / "@profile" / ${} syntax. */
static int name_ok(const char *s) {
    if (!*s) return 0;
    for (; *s; s++)
        if (!((*s >= 'a' && *s <= 'z') || (*s >= 'A' && *s <= 'Z') || (*s >= '0' && *s <= '9') || *s == '_' || *s == '-')) return 0;
    return 1;
}

int mrf_conf_profile_allowed(const char *profile, const char *allowlist) {
    if (!allowlist || !*allowlist) return 1;
    if (!profile || !*profile) return 0;
    size_t plen = strlen(profile);
    for (const char *p = allowlist; *p; ) {
        p += strspn(p, " \t,");
        size_t n = strcspn(p, ", \t");
        if (n == plen && strncmp(p, profile, n) == 0) return 1;
        p += n;
    }
    return 0;
}

int mrf_conf_parse_uri(const char *uri, mrf_conf_params_t *out_params) {
    if (!uri || !out_params) return -1;
    if (strncmp(uri, "sip:conf=", 9) && strncmp(uri, "sip:conf@", 9)) return -1;   /* not an announcement/dialog URI with a stray conf= */

    memset(out_params, 0, sizeof(*out_params));
    strcpy(out_params->profile_name, "default");

    int pr = mrf_uri_get_param(uri, "profile", ";?&", out_params->profile_name, sizeof(out_params->profile_name));
    if (pr < 0 || (pr == 0 && !name_ok(out_params->profile_name))) return -1;

    int cr = mrf_uri_get_param(uri, "conf", ";@?&", out_params->room_id, sizeof(out_params->room_id));
    if (cr == 0) return name_ok(out_params->room_id) ? 0 : -1;
    if (cr < 0) return -1;

    if (strncmp(uri, "sip:conf@", 9) == 0) {
        strcpy(out_params->room_id, "default_room");
        return 0;
    }
    return -1;
}
