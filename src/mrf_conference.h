#ifndef MRF_CONFERENCE_H
#define MRF_CONFERENCE_H

#include "mod_mrf.h"

typedef struct {
    char room_id[128];
    char profile_name[64];
} mrf_conf_params_t;

int mrf_conf_parse_uri(const char *uri, mrf_conf_params_t *out_params);

#endif /* MRF_CONFERENCE_H */
