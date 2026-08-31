#ifndef MRF_SIP_H
#define MRF_SIP_H

#include <stddef.h>
#include "mod_mrf.h"

int mrf_sip_parse_pa_identity(const char *header_val, char *out_identity, size_t max_len);
int mrf_sip_parse_charging_vector(const char *header_val, char *out_icid, size_t icid_len, char *out_orig_ioi, size_t orig_len, char *out_term_ioi, size_t term_len);
int mrf_sip_validate_sdp_amr(const char *sdp_body, mrf_codec_params_t *out_params);

#endif /* MRF_SIP_H */
