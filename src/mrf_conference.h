#ifndef MRF_CONFERENCE_H
#define MRF_CONFERENCE_H

#include "mod_mrf.h"

typedef struct {
    char room_id[128];
    char profile_name[64];
} mrf_conf_params_t;

int mrf_conf_parse_uri(const char *uri, mrf_conf_params_t *out_params);

/* Policy: 1 if profile is in the comma-separated allowlist (spaces around names ignored).
 * NULL/empty list = any profile. */
int mrf_conf_profile_allowed(const char *profile, const char *allowlist);

#endif /* MRF_CONFERENCE_H */
