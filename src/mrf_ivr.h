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

/* 0 on success. play= must be a RELATIVE path (resolved against sound-root by the module): segments of
 * [A-Za-z0-9._+@,~-] separated by single '/', no "." / ".." segments, no ':' (so no schemes, no file://),
 * no leading '/', no FreeSWITCH variable syntax. Over-long values are rejected, not truncated.
 * repeat is clamped to [1, MRF_IVR_MAX_REPEAT]. */
int mrf_ivr_parse_uri(const char *uri, mrf_ivr_params_t *out_params);

/* Join root and a relative play path into out ("<root>/<rel>"). root must be a non-empty absolute
 * directory, rel must not start with '/'. 0 on success, -1 on bad input or if out is too small. */
int mrf_ivr_resolve(const char *root, const char *rel, char *out, size_t out_len);

/* Containment: 1 if the absolute path lies strictly under root (whole-directory match, so "/a/b-evil"
 * is not under "/a/b"). Used on realpath() results so symlinks cannot leave the sound root.
 * NULL/empty path or root = 0 (deny). */
int mrf_ivr_path_allowed(const char *path, const char *root);

#endif /* MRF_IVR_H */
