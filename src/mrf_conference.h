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

#ifndef MRF_CONFERENCE_H
#define MRF_CONFERENCE_H

#include "mod_mrf.h"

typedef struct {
    char room_id[128];
    char profile_name[64];
} mrf_conf_params_t;

int mrf_conf_parse_uri(const char *uri, mrf_conf_params_t *out_params);

/* Policy: 1 if profile is in the comma-separated allowlist (spaces around names ignored).
 * NULL/empty list = any profile. */
int mrf_conf_profile_allowed(const char *profile, const char *allowlist);

#endif /* MRF_CONFERENCE_H */
