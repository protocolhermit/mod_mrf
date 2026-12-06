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

#ifndef MRF_CHARGING_H
#define MRF_CHARGING_H

#include <stddef.h>
#include "mod_mrf.h"

typedef struct {
    char header_name[64];
    char header_value[128];
} mrf_event_header_t;

#define MRF_MAX_EVENT_HEADERS 16   /* build_event_headers adds 12; the rest is headroom */

typedef struct {
    mrf_event_header_t headers[MRF_MAX_EVENT_HEADERS];
    size_t header_count;
} mrf_charging_event_data_t;

/* event_type: "START" (answered) or "STOP" (session ended); required. */
int mrf_charging_build_event_headers(const mrf_session_t *session, mrf_charging_event_data_t *out_data, const char *event_type);
int mrf_charging_emit_event(const mrf_session_t *session, const char *event_type);

#endif /* MRF_CHARGING_H */
