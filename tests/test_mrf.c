#include <stdio.h>
#include <string.h>
#include <assert.h>
#include "mrf_sip.h"
#include "mrf_ivr.h"
#include "mrf_conference.h"
#include "mrf_charging.h"

void test_pa_identity_parsing(void) {
    char id[128];
    int res = mrf_sip_parse_pa_identity("<sip:alice@ims.mnc001.mcc001.3gppnetwork.org>", id, sizeof(id));
    assert(res == 0);
    assert(strcmp(id, "sip:alice@ims.mnc001.mcc001.3gppnetwork.org") == 0);
    printf("PASS: test_pa_identity_parsing\n");
}

void test_charging_vector_parsing(void) {
    char icid[64], orig_ioi[64], term_ioi[64];
    const char *header = "P-Charging-Vector: icid-value=\"123456789@mrf.net\";orig-ioi=operatorA.net;term-ioi=operatorB.net";
    int res = mrf_sip_parse_charging_vector(header, icid, sizeof(icid), orig_ioi, sizeof(orig_ioi), term_ioi, sizeof(term_ioi));
    assert(res == 0);
    assert(strcmp(icid, "123456789@mrf.net") == 0);
    assert(strcmp(orig_ioi, "operatorA.net") == 0);
    assert(strcmp(term_ioi, "operatorB.net") == 0);
    printf("PASS: test_charging_vector_parsing\n");
}

void test_sdp_amr_validation(void) {
    mrf_codec_params_t params;
    const char *sdp = "v=0\r\no=- 123 456 IN IP4 10.0.0.1\r\nm=audio 10000 RTP/AVP 96\r\na=rtpmap:96 AMR-WB/16000/1\r\na=fmtp:96 octet-align=1;mode-set=0,1,2\r\n";
    int res = mrf_sip_validate_sdp_amr(sdp, &params);
    assert(res == 0);
    assert(strcmp(params.codec_name, "AMR-WB") == 0);
    assert(params.octet_aligned == 1);
    assert(strcmp(params.mode_set, "0,1,2") == 0);
    printf("PASS: test_sdp_amr_validation\n");
}

void test_ivr_uri_parsing(void) {
    mrf_ivr_params_t params;
    const char *uri = "sip:annc@mrf.net;play=file:///tmp/welcome.wav;repeat=3";
    int res = mrf_ivr_parse_uri(uri, &params);
    assert(res == 0);
    assert(strcmp(params.file_path, "file:///tmp/welcome.wav") == 0);
    assert(params.repeat_count == 3);
    printf("PASS: test_ivr_uri_parsing\n");
}

void test_conf_uri_parsing(void) {
    mrf_conf_params_t params;
    const char *uri = "sip:conf=room999@mrf.net;profile=ultrahd";
    int res = mrf_conf_parse_uri(uri, &params);
    assert(res == 0);
    assert(strcmp(params.room_id, "room999") == 0);
    assert(strcmp(params.profile_name, "ultrahd") == 0);
    printf("PASS: test_conf_uri_parsing\n");
}

void test_charging_event_building(void) {
    mrf_session_t session;
    memset(&session, 0, sizeof(session));
    session.pa_identity = "sip:alice@ims.net";
    session.icid = "icid-12345";
    session.orig_ioi = "operatorA.net";
    session.term_ioi = "operatorB.net";
    session.service_type = MRF_SERVICE_IVR;
    session.resource_uri = "sip:annc@mrf.net;play=prompt.wav";
    strncpy(session.codec_params.codec_name, "AMR-WB", sizeof(session.codec_params.codec_name) - 1);

    mrf_charging_event_data_t event_data;
    int res = mrf_charging_build_event_headers(&session, &event_data);
    assert(res == 0);
    assert(event_data.header_count == 12);
    assert(strcmp(event_data.headers[1].header_value, MRF_EVENT_CHARGING) == 0);
    assert(strcmp(event_data.headers[3].header_value, "icid-12345") == 0);

    int emit_res = mrf_charging_emit_event(&session);
    assert(emit_res == 0);
    printf("PASS: test_charging_event_building\n");
}

int main(void) {
    printf("=== Running mod_mrf SIP/SDP Unit Tests ===\n"); fflush(stdout);
    test_pa_identity_parsing(); fflush(stdout);
    test_charging_vector_parsing(); fflush(stdout);
    test_sdp_amr_validation(); fflush(stdout);
    test_ivr_uri_parsing(); fflush(stdout);
    test_conf_uri_parsing(); fflush(stdout);
    test_charging_event_building(); fflush(stdout);
    printf("ALL SIP/SDP TESTS PASSED.\n"); fflush(stdout);
    return 0;
}


