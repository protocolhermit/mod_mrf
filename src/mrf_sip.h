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

#ifndef MRF_SIP_H
#define MRF_SIP_H

#include <stddef.h>
#include "mod_mrf.h"

int mrf_sip_parse_pa_identity(const char *header_val, char *out_identity, size_t max_len);
int mrf_sip_parse_charging_vector(const char *header_val, char *out_icid, size_t icid_len, char *out_orig_ioi, size_t orig_len, char *out_term_ioi, size_t term_len);
/* Build "sip:user@host[;params]" from FreeSWITCH sip_req_user/host/params. -1 on NULL/overflow. */
int mrf_sip_build_req_uri(const char *user, const char *host, const char *params, char *out, size_t out_len);
/* Copy value of `key=` (key must start the string or follow one of ":;?&") up to any char in `stop`.
 * Returns 0 found, 1 absent, -1 value longer than out_len (never truncates). */
int mrf_uri_get_param(const char *uri, const char *key, const char *stop, char *out, size_t out_len);
/* 1 if item is one of the comma/space separated names in csv (exact match; icase = ASCII case-insensitive). */
int mrf_csv_contains(const char *csv, const char *item, int icase);
int mrf_sip_validate_sdp_amr(const char *sdp_body, mrf_codec_params_t *out_params);

#endif /* MRF_SIP_H */
