#ifndef MRF_IVR_H
#define MRF_IVR_H

#include "mod_mrf.h"

typedef struct {
    char file_path[256];
    int repeat_count;
} mrf_ivr_params_t;

int mrf_ivr_parse_uri(const char *uri, mrf_ivr_params_t *out_params);

#endif /* MRF_IVR_H */
