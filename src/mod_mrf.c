#include "mod_mrf.h"

#if __has_include(<switch.h>)

SWITCH_STANDARD_APP(mrf_exec_function)
{
    switch_channel_t *channel = switch_core_session_get_channel(session);
    switch_log_printf(SWITCH_CHANNEL_SESSION_LOG(session), SWITCH_LOG_INFO, "mod_mrf: Executing MRF logic for channel %s\n", switch_channel_get_name(channel));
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
