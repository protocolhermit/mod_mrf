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

#ifndef MRF_IVR_H
#define MRF_IVR_H

#include "mod_mrf.h"

#define MRF_IVR_MAX_REPEAT 10

typedef struct {
    char file_path[256];
    int repeat_count;
} mrf_ivr_params_t;

/* 0 on success. Rejects (-1) anything but an absolute local path (optionally file://),
 * no "..", no FreeSWITCH variable/API syntax; repeat is clamped to [1, MRF_IVR_MAX_REPEAT]. */
int mrf_ivr_parse_uri(const char *uri, mrf_ivr_params_t *out_params);

/* Policy: 1 if play_uri (plain path or file://path) lies under root. NULL/empty root = unrestricted. */
int mrf_ivr_path_allowed(const char *play_uri, const char *root);

#endif /* MRF_IVR_H */
