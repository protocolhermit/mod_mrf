#include "mod_mrf.h"
#include "mrf_sip.h"
#include "mrf_ivr.h"
#include "mrf_conference.h"
#include "mrf_charging.h"

#if __has_include(<switch.h>)

SWITCH_STANDARD_APP(mrf_exec_function)
{
    switch_channel_t *channel = switch_core_session_get_channel(session);
    switch_memory_pool_t *pool = switch_core_session_get_pool(session);

    switch_log_printf(SWITCH_CHANNEL_SESSION_LOG(session), SWITCH_LOG_INFO, "mod_mrf: Executing 3GPP MRF logic for channel %s\n", switch_channel_get_name(channel));

    mrf_session_t *mrf_sess = switch_core_session_alloc(pool, sizeof(mrf_session_t));
    memset(mrf_sess, 0, sizeof(mrf_session_t));
    mrf_sess->fs_session = session;
    mrf_sess->start_time = switch_micro_time_now();

    const char *pa_id = switch_channel_get_variable(channel, "sip_h_P-Asserted-Identity");
    if (zstr(pa_id)) pa_id = switch_channel_get_variable(channel, "sip_h_From");
    if (zstr(pa_id)) pa_id = switch_channel_get_variable(channel, "caller_id_number");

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

    const char *dest = switch_channel_get_variable(channel, "destination_number");
    if (zstr(dest)) dest = switch_channel_get_variable(channel, "sip_req_uri");
    mrf_sess->resource_uri = switch_core_session_strdup(session, dest ? dest : "");

    mrf_ivr_params_t ivr_params;
    mrf_conf_params_t conf_params;

    if (mrf_ivr_parse_uri(mrf_sess->resource_uri, &ivr_params) == 0) {
        mrf_sess->service_type = MRF_SERVICE_IVR;
        switch_log_printf(SWITCH_CHANNEL_SESSION_LOG(session), SWITCH_LOG_INFO, "mod_mrf: Dispatching IVR playback file=%s repeat=%d\n", ivr_params.file_path, ivr_params.repeat_count);
        for (int i = 0; i < ivr_params.repeat_count && switch_channel_ready(channel); i++) {
            switch_core_session_execute_application(session, "playback", ivr_params.file_path);
        }
    } else if (mrf_conf_parse_uri(mrf_sess->resource_uri, &conf_params) == 0) {
        mrf_sess->service_type = MRF_SERVICE_CONFERENCE;
        char conf_app_args[256];
        if (zstr(conf_params.profile_name) || !strcmp(conf_params.profile_name, "default")) {
            snprintf(conf_app_args, sizeof(conf_app_args), "%s", conf_params.room_id);
        } else {
            snprintf(conf_app_args, sizeof(conf_app_args), "%s@%s", conf_params.room_id, conf_params.profile_name);
        }
        switch_core_session_execute_application(session, "conference", conf_app_args);
    } else {
        switch_log_printf(SWITCH_CHANNEL_SESSION_LOG(session), SWITCH_LOG_WARNING, "mod_mrf: Unrecognized MRF Request-URI %s\n", mrf_sess->resource_uri);
    }

    mrf_sess->end_time = switch_micro_time_now();
    mrf_charging_emit_event(mrf_sess);
}

SWITCH_STANDARD_API(mrf_api_function)
{
    if (zstr(cmd)) {
        stream->write_function(stream, "-USAGE: mrf [status|sessions|conf list]\n");
        return SWITCH_STATUS_SUCCESS;
    }

    if (!strcmp(cmd, "status")) {
        stream->write_function(stream, "+OK mod_mrf Release 19 (MRFC/MRFP Integrated) Active\n");
    } else if (!strcmp(cmd, "sessions")) {
        stream->write_function(stream, "Active MRF Sessions: 0\n");
    } else if (!strcmp(cmd, "conf list")) {
        stream->write_function(stream, "Active MRF Conferences: 0\n");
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

    SWITCH_ADD_APP(app_interface, "mrf_exec", "MRF Execution Application", "Executes 3GPP MRF handling", mrf_exec_function, "[options]", SAF_NONE);
    SWITCH_ADD_API(api_interface, "mrf", "MRF API", mrf_api_function, "[status|sessions|conf list]");

    switch_log_printf(SWITCH_CHANNEL_LOG, SWITCH_LOG_INFO, "mod_mrf loaded successfully.\n");

    return SWITCH_STATUS_SUCCESS;
}

SWITCH_MODULE_UNLOAD_FUNCTION(mod_mrf_unload)
{
    switch_log_printf(SWITCH_CHANNEL_LOG, SWITCH_LOG_INFO, "mod_mrf unloaded.\n");
    return SWITCH_STATUS_SUCCESS;
}

SWITCH_MODULE_DEFINITION(mod_mrf, mod_mrf_load, mod_mrf_unload, NULL);

#else

SWITCH_MODULE_LOAD_FUNCTION(mod_mrf_load)
{
    (void)pool;
    (void)module_interface;
    return SWITCH_STATUS_SUCCESS;
}

SWITCH_MODULE_UNLOAD_FUNCTION(mod_mrf_unload)
{
    return SWITCH_STATUS_SUCCESS;
}

#endif
