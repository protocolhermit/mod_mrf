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
