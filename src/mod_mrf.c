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

#include "mod_mrf.h"
#include "mrf_sip.h"
#include "mrf_ivr.h"
#include "mrf_conference.h"
#include "mrf_charging.h"

#include <limits.h>
#include <stdlib.h>

#if __has_include(<switch.h>)

SWITCH_MODULE_DEFINITION(mod_mrf, mod_mrf_load, mod_mrf_shutdown, NULL);

/* Live-session counters for the "mrf" CLI. */
static switch_atomic_t g_active, g_active_ivr, g_active_conf;

/* Policy from mrf.conf (empty = unrestricted). Written only at load time. */
static char g_sound_root[256];
static char g_play_schemes[256];   /* play-schemes allowlist for scheme:// values; empty = any */
static char g_conf_profiles[256];
static long g_interim_secs = 60;   /* interim-interval; 0 disables interim events */

static void mrf_load_config(void)
{
    switch_xml_t cfg, xml, settings, param;
    /* play= is relative to sound-root; default to FreeSWITCH's own sounds directory */
    if (SWITCH_GLOBAL_dirs.sounds_dir) snprintf(g_sound_root, sizeof(g_sound_root), "%s", SWITCH_GLOBAL_dirs.sounds_dir);
    if (!(xml = switch_xml_open_cfg("mrf.conf", &cfg, NULL))) return;
    if ((settings = switch_xml_child(cfg, "settings"))) {
        for (param = switch_xml_child(settings, "param"); param; param = param->next) {
            const char *name = switch_xml_attr_soft(param, "name"), *val = switch_xml_attr_soft(param, "value");
            if (!strcmp(name, "sound-root")) snprintf(g_sound_root, sizeof(g_sound_root), "%s", val);
            else if (!strcmp(name, "interim-interval")) { g_interim_secs = strtol(val, NULL, 10); if (g_interim_secs < 0) g_interim_secs = 0; }
            else if (!strcmp(name, "play-schemes")) snprintf(g_play_schemes, sizeof(g_play_schemes), "%s", val);
            else if (!strcmp(name, "conference-profiles")) snprintf(g_conf_profiles, sizeof(g_conf_profiles), "%s", val);
        }
    }
    switch_xml_free(xml);
}

/* A charging event for this session: START (answered), INTERIM (periodic), STOP (ended).
 * Serialised so no INTERIM can follow STOP; STOP marks the session done. */
static void mrf_emit(mrf_session_t *mrf_sess, const char *type)
{
    switch_mutex_t *lk = mrf_sess->lock;
    int stop = !strcmp(type, "STOP");
    switch_mutex_lock(lk);
    if (!mrf_sess->done) {
        mrf_sess->end_time = switch_micro_time_now();
        mrf_charging_emit_event(mrf_sess, type);
        if (stop) mrf_sess->done = 1;
    }
    switch_mutex_unlock(lk);
}

/* Runs on the core scheduler thread, not the session thread, so it can report while playback/conference blocks. */
static void mrf_interim_task(switch_scheduler_task_t *task)
{
    switch_core_session_t *s = switch_core_session_locate((const char *)task->cmd_arg);
    task->repeat = 0;                                  /* stop unless the session is still running */
    if (!s) return;
    mrf_session_t *m = switch_channel_get_private(switch_core_session_get_channel(s), "mrf_session");
    if (m && !m->done) {
        mrf_emit(m, "INTERIM");
        task->repeat = (uint32_t)g_interim_secs;
    }
    switch_core_session_rwunlock(s);
}

static void mrf_start_interim(switch_core_session_t *session)
{
    if (g_interim_secs <= 0) return;
    char *uuid = strdup(switch_core_session_get_uuid(session));   /* freed by the scheduler (SSHF_FREE_ARG) */
    if (!uuid) return;
    switch_scheduler_add_task(switch_epoch_time_now(NULL) + g_interim_secs, mrf_interim_task, "mrf_interim", "mrf_interim", 0, uuid, SSHF_FREE_ARG);
}

/* True if the last application ran but reported a failure (e.g. playback "FILE NOT FOUND"). */
static int mrf_app_failed(switch_channel_t *channel, switch_status_t status)
{
    const char *resp = switch_channel_get_variable(channel, "current_application_response");
    return status != SWITCH_STATUS_SUCCESS || (resp && (strcasestr(resp, "NOT FOUND") || strcasestr(resp, "ERROR")));
}

/* Turn a parsed play= into what is handed to playback. Plain/relative and file:///abs paths must end up inside
 * sound-root (for a file that exists this is checked on the realpath(), so symlinks cannot escape; a missing file is
 * passed through so playback reports it). Other scheme:// values go through unchanged if play-schemes allows them.
 * Returns 0 and fills out, or -1 and fills why. */
static int mrf_resolve_play(const mrf_ivr_params_t *p, char *out, size_t out_len, char *why, size_t why_len)
{
    char real[PATH_MAX], real_root[PATH_MAX];

    if (p->kind == MRF_PLAY_STREAM) {
        if (!mrf_ivr_scheme_allowed(p->scheme, g_play_schemes)) { snprintf(why, why_len, "scheme %s not allowed", p->scheme); return -1; }
        if (snprintf(out, out_len, "%s", p->file_path) >= (int)out_len) { snprintf(why, why_len, "play value too long"); return -1; }
        return 0;
    }
    if (p->kind == MRF_PLAY_FILE_ABS) {
        if (!mrf_ivr_path_allowed(p->file_path, g_sound_root) || snprintf(out, out_len, "%s", p->file_path) >= (int)out_len) {
            snprintf(why, why_len, "path not allowed (outside sound-root %s)", g_sound_root);
            return -1;
        }
    } else if (mrf_ivr_resolve(g_sound_root, p->file_path, out, out_len) != 0) {
        snprintf(why, why_len, "cannot resolve under sound-root %s", g_sound_root);
        return -1;
    }
    if (realpath(out, real) && (!realpath(g_sound_root, real_root) || !mrf_ivr_path_allowed(real, real_root))) {
        snprintf(why, why_len, "path not allowed (outside sound-root %s)", g_sound_root);
        return -1;
    }
    return 0;
}

/* RFC 4240 announcement: answer, then play the file repeat_count times (stops on failure/hangup). */
static void mrf_run_ivr(switch_core_session_t *session, switch_channel_t *channel, mrf_session_t *mrf_sess, const mrf_ivr_params_t *p, const char *play_path)
{
    switch_log_printf(SWITCH_CHANNEL_SESSION_LOG(session), SWITCH_LOG_INFO, "mod_mrf: Dispatching IVR playback file=%s repeat=%d\n", play_path, p->repeat_count);
    if (switch_channel_answer(channel) != SWITCH_STATUS_SUCCESS) { mrf_sess->outcome = MRF_RESULT_FAILED; return; }

    mrf_sess->answer_time = switch_micro_time_now();
    mrf_emit(mrf_sess, "START");
    mrf_start_interim(session);
    /* Without a timer, playback paces itself off inbound RTP and stalls if the UE sends none. */
    if (zstr(switch_channel_get_variable(channel, "timer_name"))) switch_channel_set_variable(channel, "timer_name", "soft");
    for (int i = 0; i < p->repeat_count && switch_channel_ready(channel); i++) {
        switch_status_t st = switch_core_session_execute_application(session, "playback", play_path);
        if (mrf_app_failed(channel, st)) { mrf_sess->outcome = MRF_RESULT_FAILED; break; }
    }
}

/* TS 24.147 conference: hand the caller to FreeSWITCH's conference app as room[@profile]. */
static void mrf_run_conference(switch_core_session_t *session, switch_channel_t *channel, mrf_session_t *mrf_sess, const mrf_conf_params_t *p)
{
    char args[256];
    if (zstr(p->profile_name) || !strcmp(p->profile_name, "default")) snprintf(args, sizeof(args), "%s", p->room_id);
    else snprintf(args, sizeof(args), "%s@%s", p->room_id, p->profile_name);

    mrf_sess->answer_time = switch_micro_time_now();   /* the conference app answers the channel itself */
    mrf_emit(mrf_sess, "START");
    mrf_start_interim(session);
    if (mrf_app_failed(channel, switch_core_session_execute_application(session, "conference", args))) mrf_sess->outcome = MRF_RESULT_FAILED;
}

/* Fill identity, charging vector, codec and the full Request-URI on mrf_sess from the channel. */
static void mrf_collect_session_info(switch_core_session_t *session, switch_channel_t *channel, mrf_session_t *mrf_sess)
{
    /* Only the asserted identity is billable; From/caller-id are caller-controlled, so no fallback.
     * sofia keeps just the user part unless the profile sets p-asserted-id-parse=verbatim. */
    const char *pa_id = switch_channel_get_variable(channel, "sip_P-Asserted-Identity");

    char pa_buf[256] = {0};
    mrf_sip_parse_pa_identity(pa_id, pa_buf, sizeof(pa_buf));
    mrf_sess->pa_identity = switch_core_session_strdup(session, pa_buf);

    const char *pcv = switch_channel_get_variable(channel, "sip_h_P-Charging-Vector");
    char icid_buf[128] = {0}, orig_buf[128] = {0}, term_buf[128] = {0};
    mrf_sip_parse_charging_vector(pcv, icid_buf, sizeof(icid_buf), orig_buf, sizeof(orig_buf), term_buf, sizeof(term_buf));

    if (zstr(icid_buf)) {
        snprintf(icid_buf, sizeof(icid_buf), "mrf-local-%s", switch_core_session_get_uuid(session));
    }

    mrf_sess->icid = switch_core_session_strdup(session, icid_buf);
    mrf_sess->orig_ioi = switch_core_session_strdup(session, orig_buf);
    mrf_sess->term_ioi = switch_core_session_strdup(session, term_buf);

    const char *sdp = switch_channel_get_variable(channel, "switch_r_sdp");
    mrf_sip_validate_sdp_amr(sdp, &mrf_sess->codec_params);

    /* destination_number is only the user part and sip_req_uri has no scheme/params; rebuild the full URI. */
    char req_uri[512] = {0};
    if (mrf_sip_build_req_uri(switch_channel_get_variable(channel, "sip_req_user"),
                              switch_channel_get_variable(channel, "sip_req_host"),
                              switch_channel_get_variable(channel, "sip_req_params"),
                              req_uri, sizeof(req_uri)) != 0) {
        req_uri[0] = '\0';
    }
    mrf_sess->resource_uri = switch_core_session_strdup(session, req_uri);
}

SWITCH_STANDARD_APP(mrf_exec_function)
{
    switch_atomic_inc(&g_active);
    switch_channel_t *channel = switch_core_session_get_channel(session);

    switch_log_printf(SWITCH_CHANNEL_SESSION_LOG(session), SWITCH_LOG_INFO, "mod_mrf: Executing 3GPP MRF logic for channel %s\n", switch_channel_get_name(channel));

    mrf_session_t *mrf_sess = switch_core_session_alloc(session, sizeof(mrf_session_t));
    memset(mrf_sess, 0, sizeof(mrf_session_t));
    mrf_sess->fs_session = session;
    switch_mutex_init((switch_mutex_t **)&mrf_sess->lock, SWITCH_MUTEX_NESTED, switch_core_session_get_pool(session));
    switch_channel_set_private(channel, "mrf_session", mrf_sess);
    mrf_sess->start_time = switch_micro_time_now();

    mrf_collect_session_info(session, channel, mrf_sess);

    mrf_ivr_params_t ivr_params;
    mrf_conf_params_t conf_params;

    char play_path[PATH_MAX], why[160];

    if (mrf_ivr_parse_uri(mrf_sess->resource_uri, &ivr_params) == 0 && mrf_resolve_play(&ivr_params, play_path, sizeof(play_path), why, sizeof(why)) != 0) {
        switch_log_printf(SWITCH_CHANNEL_SESSION_LOG(session), SWITCH_LOG_WARNING, "mod_mrf: play=%s rejected: %s\n", ivr_params.file_path, why);
    } else if (mrf_ivr_parse_uri(mrf_sess->resource_uri, &ivr_params) == 0) {
        mrf_sess->service_type = MRF_SERVICE_IVR;
        switch_atomic_inc(&g_active_ivr);
        mrf_run_ivr(session, channel, mrf_sess, &ivr_params, play_path);
    } else if (mrf_conf_parse_uri(mrf_sess->resource_uri, &conf_params) == 0 && !mrf_conf_profile_allowed(conf_params.profile_name, g_conf_profiles)) {
        switch_log_printf(SWITCH_CHANNEL_SESSION_LOG(session), SWITCH_LOG_WARNING, "mod_mrf: conference profile not allowed: %s\n", conf_params.profile_name);
    } else if (mrf_conf_parse_uri(mrf_sess->resource_uri, &conf_params) == 0) {
        mrf_sess->service_type = MRF_SERVICE_CONFERENCE;
        switch_atomic_inc(&g_active_conf);
        mrf_run_conference(session, channel, mrf_sess, &conf_params);
    } else {
        switch_log_printf(SWITCH_CHANNEL_SESSION_LOG(session), SWITCH_LOG_WARNING, "mod_mrf: Unrecognized MRF Request-URI %s\n", mrf_sess->resource_uri);
    }

    if (mrf_sess->service_type == MRF_SERVICE_IVR) switch_atomic_dec(&g_active_ivr);
    else if (mrf_sess->service_type == MRF_SERVICE_CONFERENCE) switch_atomic_dec(&g_active_conf);
    switch_atomic_dec(&g_active);
    if (mrf_sess->service_type != MRF_SERVICE_UNKNOWN) mrf_emit(mrf_sess, "STOP");   /* rejected URIs are not billable */
}

SWITCH_STANDARD_API(mrf_api_function)
{
    if (zstr(cmd)) {
        stream->write_function(stream, "-USAGE: mrf [status|sessions|conf list]\n");
        return SWITCH_STATUS_SUCCESS;
    }

    if (!strcasecmp(cmd, "status")) {
        stream->write_function(stream, "+OK mod_mrf Release 19 (MRFC/MRFP Integrated) Active\n");
    } else if (!strcasecmp(cmd, "sessions")) {
        stream->write_function(stream, "Active MRF Sessions: %u (IVR: %u, Conference: %u)\n",
                               switch_atomic_read(&g_active), switch_atomic_read(&g_active_ivr), switch_atomic_read(&g_active_conf));
    } else if (!strcasecmp(cmd, "conf list")) {
        stream->write_function(stream, "Active MRF Conference Sessions: %u\n", switch_atomic_read(&g_active_conf));
    } else {
        stream->write_function(stream, "-ERR Unknown mrf command\n");
    }

    return SWITCH_STATUS_SUCCESS;
}

SWITCH_MODULE_LOAD_FUNCTION(mod_mrf_load)
{
    switch_api_interface_t *api_interface;
    switch_application_interface_t *app_interface;

    *module_interface = switch_loadable_module_create_module_interface(pool, modname);
    mrf_load_config();

    SWITCH_ADD_APP(app_interface, "mrf_exec", "MRF Execution Application", "Executes 3GPP MRF handling", mrf_exec_function, "[options]", SAF_NONE);
    SWITCH_ADD_API(api_interface, "mrf", "MRF API", mrf_api_function, "[status|sessions|conf list]");

    switch_log_printf(SWITCH_CHANNEL_LOG, SWITCH_LOG_INFO, "mod_mrf loaded successfully.\n");

    return SWITCH_STATUS_SUCCESS;
}

SWITCH_MODULE_SHUTDOWN_FUNCTION(mod_mrf_shutdown)
{
    switch_log_printf(SWITCH_CHANNEL_LOG, SWITCH_LOG_INFO, "mod_mrf unloaded.\n");
    return SWITCH_STATUS_SUCCESS;
}

#else

SWITCH_MODULE_LOAD_FUNCTION(mod_mrf_load)
{
    (void)pool;
    (void)module_interface;
    return SWITCH_STATUS_SUCCESS;
}

SWITCH_MODULE_SHUTDOWN_FUNCTION(mod_mrf_shutdown)
{
    return SWITCH_STATUS_SUCCESS;
}

#endif
