#ifndef MOD_MRF_H
#define MOD_MRF_H

#if __has_include(<switch.h>)
#include <switch.h>
#else
#include <stdint.h>
#include <inttypes.h>
typedef struct switch_core_session switch_core_session_t;
typedef int64_t switch_time_t;
typedef enum { SWITCH_STATUS_SUCCESS = 0, SWITCH_STATUS_FALSE = 1 } switch_status_t;
typedef void switch_loadable_module_interface_t;
typedef void switch_memory_pool_t;
#ifndef SWITCH_MODULE_LOAD_FUNCTION
#define SWITCH_MODULE_LOAD_FUNCTION(name) switch_status_t name(switch_loadable_module_interface_t **module_interface, switch_memory_pool_t *pool)
#endif
#ifndef SWITCH_MODULE_SHUTDOWN_FUNCTION
#define SWITCH_MODULE_SHUTDOWN_FUNCTION(name) switch_status_t name(void)
#endif
#ifndef SWITCH_MODULE_DEFINITION
#define SWITCH_MODULE_DEFINITION(name, load, unload, shutdown)
#endif
#endif

#define MRF_EVENT_CHARGING "mrf::charging_event"

typedef enum {
    MRF_SERVICE_UNKNOWN = 0,
    MRF_SERVICE_IVR,
    MRF_SERVICE_CONFERENCE
} mrf_service_type_t;

typedef enum {
    MRF_RESULT_OK = 0,
    MRF_RESULT_FAILED
} mrf_result_t;

typedef struct {
    uint8_t octet_aligned;
    char mode_set[64];
    uint32_t payload_type;
    char codec_name[32];
} mrf_codec_params_t;

typedef struct {
    switch_core_session_t *fs_session;
    char *pa_identity;
    char *icid;
    char *orig_ioi;
    char *term_ioi;
    mrf_service_type_t service_type;
    volatile int done;             /* set under lock when STOP is emitted; the interim task checks it */
    void *lock;                    /* switch_mutex_t*, serialises START/INTERIM/STOP emission */
    mrf_result_t outcome;          /* FAILED if the answer/playback/conference app did not succeed */
    char *resource_uri;
    mrf_codec_params_t codec_params;
    switch_time_t start_time;
    switch_time_t answer_time;
    switch_time_t end_time;
} mrf_session_t;

SWITCH_MODULE_LOAD_FUNCTION(mod_mrf_load);
SWITCH_MODULE_SHUTDOWN_FUNCTION(mod_mrf_shutdown);

#endif /* MOD_MRF_H */
