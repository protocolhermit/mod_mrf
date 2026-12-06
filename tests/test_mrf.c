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
    const char *uri = "sip:annc@mrf.net;play=en/us/welcome.wav;repeat=3";
    int res = mrf_ivr_parse_uri(uri, &params);
    assert(res == 0);
    assert(strcmp(params.file_path, "en/us/welcome.wav") == 0);   /* relative to sound-root; resolved by the module */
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
    int res = mrf_charging_build_event_headers(&session, &event_data, "STOP");
    assert(res == 0);
    assert(event_data.header_count == 12);
    /* FreeSWITCH sets Event-Name/Event-Subclass itself; adding them again duplicates the header */
    for (size_t i = 0; i < event_data.header_count; i++) {
        assert(strcmp(event_data.headers[i].header_name, "Event-Name") != 0);
        assert(strcmp(event_data.headers[i].header_name, "Event-Subclass") != 0);
    }
    assert(strcmp(event_data.headers[0].header_name, "P-Asserted-Identity") == 0);
    assert(strcmp(event_data.headers[1].header_value, "icid-12345") == 0);
    assert(strcmp(event_data.headers[10].header_name, "MRF-Result") == 0 && strcmp(event_data.headers[10].header_value, "OK") == 0);
    assert(strcmp(event_data.headers[11].header_name, "MRF-Event-Type") == 0 && strcmp(event_data.headers[11].header_value, "STOP") == 0);
    session.outcome = MRF_RESULT_FAILED;
    assert(mrf_charging_build_event_headers(&session, &event_data, "STOP") == 0);
    assert(strcmp(event_data.headers[10].header_value, "FAILED") == 0);
    assert(mrf_charging_build_event_headers(&session, &event_data, NULL) != 0);     /* event type is required */

    int emit_res = mrf_charging_emit_event(&session, "STOP");
    assert(emit_res == 0);
    printf("PASS: test_charging_event_building\n");
}


/* ---- negative / security tests ---- */
static int ivr(const char *u, mrf_ivr_params_t *p) { return mrf_ivr_parse_uri(u, p); }
static int conf(const char *u, mrf_conf_params_t *p) { return mrf_conf_parse_uri(u, p); }

void test_ivr_play_kinds(void) {
    mrf_ivr_params_t p;
    /* no scheme://  -> relative file under sound-root */
    assert(ivr("sip:annc@mrf.net;play=ok.wav", &p) == 0 && p.kind == MRF_PLAY_FILE_REL && strcmp(p.file_path, "ok.wav") == 0);
    assert(ivr("sip:annc@mrf.net;play=en/us/a-b_c.1.wav", &p) == 0 && p.kind == MRF_PLAY_FILE_REL);
    /* file://<absolute> -> absolute file; the module requires it to lie inside sound-root */
    assert(ivr("sip:annc@mrf.net;play=file:///var/sounds/a.wav", &p) == 0 && p.kind == MRF_PLAY_FILE_ABS && strcmp(p.file_path, "/var/sounds/a.wav") == 0);
    /* any other scheme:// -> stream/URL passed to playback unchanged */
    assert(ivr("sip:annc@mrf.net;play=tone_stream://%25(1000,0,350)", &p) == 0 && p.kind == MRF_PLAY_STREAM);   /* SIP-escaped % */
    assert(strcmp(p.file_path, "tone_stream://%(1000,0,350)") == 0 && strcmp(p.scheme, "tone_stream") == 0);
    assert(ivr("sip:annc@mrf.net;play=http://h.example/x.wav", &p) == 0 && p.kind == MRF_PLAY_STREAM && strcmp(p.scheme, "http") == 0);
    assert(ivr("sip:annc@mrf.net;play=local_stream://moh;repeat=2", &p) == 0 && strcmp(p.file_path, "local_stream://moh") == 0 && p.repeat_count == 2);
    assert(ivr("sip:annc@mrf.net;play=HTTPS://h/x.wav?z", &p) == 0 && strcmp(p.file_path, "HTTPS://h/x.wav") == 0 && strcmp(p.scheme, "https") == 0);
    assert(ivr("sip:annc@mrf.net;play=http://h/x.wav&a=b", &p) == 0 && strcmp(p.file_path, "http://h/x.wav&a=b") == 0);   /* '&' is part of the value */
    /* the value is percent-decoded once, then screened: escapes cannot smuggle forbidden characters in */
    assert(ivr("sip:annc@mrf.net;play=en%2fa.wav", &p) == 0 && strcmp(p.file_path, "en/a.wav") == 0);
    assert(ivr("sip:annc@mrf.net;play=http://h/a%2520b.wav", &p) == 0 && strcmp(p.file_path, "http://h/a%20b.wav") == 0);
    printf("PASS: test_ivr_play_kinds\n");
}

void test_ivr_rejects_bad_play(void) {
    mrf_ivr_params_t p;
    assert(ivr("sip:annc@mrf.net;play=/tmp/a.wav", &p) != 0);               /* bare absolute paths are never accepted */
    assert(ivr("sip:annc@mrf.net;play=file://a.wav", &p) != 0);             /* file:// must carry an absolute path */
    assert(ivr("sip:annc@mrf.net;play=file:///a/../etc/passwd", &p) != 0);  /* traversal in absolute form */
    assert(ivr("sip:annc@mrf.net;play=file:///", &p) != 0);
    assert(ivr("sip:annc@mrf.net;play=../etc/passwd", &p) != 0);            /* traversal */
    assert(ivr("sip:annc@mrf.net;play=en/../../etc/passwd", &p) != 0);
    assert(ivr("sip:annc@mrf.net;play=a//b.wav", &p) != 0);                 /* empty path segment */
    assert(ivr("sip:annc@mrf.net;play=c:a.wav", &p) != 0);                  /* ':' without "://" is not a path char */
    assert(ivr("sip:annc@mrf.net;play=%2e%2e/b.wav", &p) != 0);             /* escaped traversal */
    assert(ivr("sip:annc@mrf.net;play=a%2e%2e%2fb.wav", &p) == 0);          /* "a../b.wav": '..' only matters as a whole segment */
    assert(ivr("sip:annc@mrf.net;play=tmp%2f%24%7Bx%7D.wav", &p) != 0);     /* escaped ${x} */
    assert(ivr("sip:annc@mrf.net;play=a%20b.wav", &p) != 0);                /* escaped space */
    assert(ivr("sip:annc@mrf.net;play=a%00b.wav", &p) != 0);                /* escaped NUL */
    assert(ivr("sip:annc@mrf.net;play=a%zzb.wav", &p) != 0 && ivr("sip:annc@mrf.net;play=a%2", &p) != 0);   /* malformed escape */
    assert(ivr("sip:annc@mrf.net;play=tone_stream://%(1,0,1)", &p) != 0);   /* bare % is not a valid escape */
    assert(ivr("sip:annc@mrf.net;play=tmp/${system id}.wav", &p) != 0);     /* variable/API expansion, anywhere */
    assert(ivr("sip:annc@mrf.net;play=tone_stream://${x}", &p) != 0);
    assert(ivr("sip:annc@mrf.net;play=http://h/`id`", &p) != 0);
    assert(ivr("sip:annc@mrf.net;play=http://h/a\"b", &p) != 0);
    assert(ivr("sip:annc@mrf.net;play=http://h/a'b", &p) != 0);
    assert(ivr("sip:annc@mrf.net;play=http://", &p) != 0);                  /* empty after scheme:// */
    assert(ivr("sip:annc@mrf.net;play=1http://h/x", &p) != 0);              /* scheme must start with a letter */
    assert(ivr("sip:annc@mrf.net;play=ht tp://h/x", &p) != 0);              /* whitespace */
    assert(ivr("sip:annc@mrf.net;play=", &p) != 0);                         /* empty */
    assert(ivr("sip:annc@mrf.net", &p) != 0);                               /* missing */
    printf("PASS: test_ivr_rejects_bad_play\n");
}

void test_ivr_repeat_capped(void) {
    mrf_ivr_params_t p;
    assert(ivr("sip:annc@mrf.net;play=a.wav;repeat=2000000000", &p) == 0);
    assert(p.repeat_count == MRF_IVR_MAX_REPEAT);
    assert(ivr("sip:annc@mrf.net;play=a.wav;repeat=99999999999999999999", &p) == 0);
    assert(p.repeat_count == MRF_IVR_MAX_REPEAT);
    assert(ivr("sip:annc@mrf.net;play=a.wav;repeat=-5", &p) == 0);
    assert(p.repeat_count == 1);
    printf("PASS: test_ivr_repeat_capped\n");
}

void test_ivr_key_boundary_and_overflow(void) {
    mrf_ivr_params_t p;
    assert(ivr("sip:annc@mrf.net;xplay=a.wav", &p) != 0);              /* xplay= is not play= */
    char big[600] = "sip:annc@mrf.net;play=";
    memset(big + strlen(big), 'a', 400);
    assert(ivr(big, &p) != 0);                                              /* too long: reject, don't truncate */
    assert(ivr("garbage", &p) != 0);
    assert(ivr(NULL, &p) != 0);
    printf("PASS: test_ivr_key_boundary_and_overflow\n");
}

void test_conf_rejects_flag_injection(void) {
    mrf_conf_params_t p;
    assert(conf("sip:conf=room+1234+flags{moderator}@mrf.net", &p) != 0);   /* PIN/flags via room */
    assert(conf("sip:conf=room1@mrf.net;profile=a+flags{moderator}", &p) != 0);
    assert(conf("sip:conf=room1@mrf.net;profile=bad name", &p) != 0);
    assert(conf("sip:conf=${x}@mrf.net", &p) != 0);
    assert(conf("sip:conf=@mrf.net", &p) != 0);                             /* empty room */
    assert(conf("sip:x@mrf.net;myconf=room1", &p) != 0);                    /* key boundary */
    printf("PASS: test_conf_rejects_flag_injection\n");
}

void test_conf_default_room(void) {
    mrf_conf_params_t p;
    assert(conf("sip:conf@mrf.net", &p) == 0);
    assert(strcmp(p.room_id, "default_room") == 0);
    assert(strcmp(p.profile_name, "default") == 0);
    assert(conf(NULL, &p) != 0);
    printf("PASS: test_conf_default_room\n");
}

void test_sip_null_and_truncation(void) {
    char id[8];
    assert(mrf_sip_parse_pa_identity(NULL, id, sizeof(id)) != 0);
    assert(mrf_sip_parse_pa_identity("<sip:verylongidentity@x>", id, sizeof(id)) == 0);
    assert(strlen(id) == 7);
    char icid[8] = "x", o[8], t[8];
    assert(mrf_sip_parse_charging_vector("icid-value=averyveryverylongvalue", icid, sizeof(icid), o, sizeof(o), t, sizeof(t)) == 0);
    assert(strlen(icid) == 7 && o[0] == '\0' && t[0] == '\0');
    printf("PASS: test_sip_null_and_truncation\n");
}

void test_req_uri_builder(void) {
    char out[256];
    assert(mrf_sip_build_req_uri("annc", "mrf.net", "play=/tmp/a.wav;repeat=2", out, sizeof(out)) == 0);
    assert(strcmp(out, "sip:annc@mrf.net;play=/tmp/a.wav;repeat=2") == 0);
    assert(mrf_sip_build_req_uri("conf", "mrf.net", NULL, out, sizeof(out)) == 0);
    assert(strcmp(out, "sip:conf@mrf.net") == 0);
    assert(mrf_sip_build_req_uri(NULL, "mrf.net", NULL, out, sizeof(out)) != 0);
    assert(mrf_sip_build_req_uri("annc", "mrf.net", "play=/tmp/a.wav", out, 10) != 0);   /* too small */
    printf("PASS: test_req_uri_builder\n");
}

void test_sdp_parsing_is_structural(void) {
    mrf_codec_params_t c;
    /* "amr"/"octet-align=1" outside the audio section must not count; PCMU offered first, AMR-WB preferred */
    const char *sdp = "v=0\r\ns=amr framework session\r\nm=video 9000 RTP/AVP 97\r\na=rtpmap:97 H264/90000\r\n"
        "a=fmtp:97 octet-align=1;mode-set=7\r\n"
        "m=audio 10000 RTP/AVP 0 96 97\r\na=rtpmap:0 PCMU/8000\r\na=rtpmap:96 amr-wb/16000/1\r\n"
        "a=fmtp:96 mode-set=0,1,2 ;octet-align=0\r\n";
    assert(mrf_sip_validate_sdp_amr(sdp, &c) == 0);
    assert(strcmp(c.codec_name, "AMR-WB") == 0 && c.payload_type == 96);
    assert(c.octet_aligned == 0);                         /* video fmtp ignored */
    assert(strcmp(c.mode_set, "0,1,2") == 0);             /* trimmed at space/semicolon */

    const char *plain = "v=0\r\ns=-\r\nm=audio 4000 RTP/AVP 8\r\n";   /* static PT, no rtpmap */
    assert(mrf_sip_validate_sdp_amr(plain, &c) == 0);
    assert(strcmp(c.codec_name, "PCMA") == 0 && c.payload_type == 8);

    const char *amr = "m=audio 4000 RTP/AVP 99\r\na=rtpmap:99 AMR/8000\r\na=fmtp:99 octet-align=1\r\n";
    assert(mrf_sip_validate_sdp_amr(amr, &c) == 0);
    assert(strcmp(c.codec_name, "AMR") == 0 && c.octet_aligned == 1);

    assert(mrf_sip_validate_sdp_amr("v=0\r\nm=video 9 RTP/AVP 97\r\n", &c) != 0);   /* no audio */
    assert(mrf_sip_validate_sdp_amr("", &c) != 0);
    assert(mrf_sip_validate_sdp_amr(NULL, &c) != 0);
    printf("PASS: test_sdp_parsing_is_structural\n");
}

void test_charging_vector_edge_cases(void) {
    char icid[32] = "stale", o[32] = "stale", t[32] = "stale";
    /* NULL header: report failure but never leave stale/uninitialised output behind */
    assert(mrf_sip_parse_charging_vector(NULL, icid, sizeof(icid), o, sizeof(o), t, sizeof(t)) != 0);
    assert(!icid[0] && !o[0] && !t[0]);
    /* keys must start a parameter: "xicid-value" / "my-orig-ioi" are not the real ones */
    assert(mrf_sip_parse_charging_vector("xicid-value=bad;my-orig-ioi=bad;term-ioi=\"q net\";icid-value=ok",
                                         icid, sizeof(icid), o, sizeof(o), t, sizeof(t)) == 0);
    assert(strcmp(icid, "ok") == 0 && !o[0] && strcmp(t, "q") == 0);
    /* NULL output buffers are allowed */
    assert(mrf_sip_parse_charging_vector("icid-value=1", NULL, 0, NULL, 0, NULL, 0) == 0);
    printf("PASS: test_charging_vector_edge_cases\n");
}

void test_policy_allowlists(void) {
    /* resolution: relative play= -> <sound-root>/<path>; root must be a non-empty absolute directory */
    char full[64];
    assert(mrf_ivr_resolve("/var/sounds", "en/a.wav", full, sizeof(full)) == 0 && strcmp(full, "/var/sounds/en/a.wav") == 0);
    assert(mrf_ivr_resolve("/var/sounds/", "a.wav", full, sizeof(full)) == 0 && strcmp(full, "/var/sounds/a.wav") == 0);
    assert(mrf_ivr_resolve("", "a.wav", full, sizeof(full)) != 0 && mrf_ivr_resolve(NULL, "a.wav", full, sizeof(full)) != 0);
    assert(mrf_ivr_resolve("relative/root", "a.wav", full, sizeof(full)) != 0);
    assert(mrf_ivr_resolve("/var/sounds", "a.wav", full, 10) != 0);                    /* too small: no truncation */
    assert(mrf_ivr_resolve("/var/sounds", "/etc/passwd", full, sizeof(full)) != 0);     /* never an absolute path */
    /* scheme allowlist: unset = any scheme; otherwise case-insensitive exact match */
    assert(mrf_ivr_scheme_allowed("http", NULL) && mrf_ivr_scheme_allowed("http", ""));
    assert(mrf_ivr_scheme_allowed("tone_stream", "tone_stream, local_stream") && mrf_ivr_scheme_allowed("TONE_STREAM", "tone_stream"));
    assert(!mrf_ivr_scheme_allowed("http", "tone_stream,local_stream") && !mrf_ivr_scheme_allowed("tone", "tone_stream"));
    assert(!mrf_ivr_scheme_allowed("", "tone_stream"));
    /* containment (applied to realpath() results by the module): whole-directory match only */
    assert(mrf_ivr_path_allowed("/var/sounds/a.wav", "/var/sounds"));
    assert(mrf_ivr_path_allowed("/var/sounds/sub/a.wav", "/var/sounds/"));
    assert(!mrf_ivr_path_allowed("/var/sounds-evil/a.wav", "/var/sounds"));
    assert(!mrf_ivr_path_allowed("/etc/a.wav", "/var/sounds"));
    assert(!mrf_ivr_path_allowed("/etc/a.wav", NULL) && !mrf_ivr_path_allowed("/etc/a.wav", ""));
    /* conference profiles: unset = any; otherwise exact match in the comma list */
    assert(mrf_conf_profile_allowed("anything", NULL) && mrf_conf_profile_allowed("anything", ""));
    assert(mrf_conf_profile_allowed("ultrahd", "default, ultrahd"));
    assert(!mrf_conf_profile_allowed("ultra", "default,ultrahd"));
    assert(!mrf_conf_profile_allowed("admin", "default,ultrahd"));
    assert(!mrf_conf_profile_allowed("", "default"));
    /* an announcement URI must not be dispatched as a conference via a stray conf= parameter */
    mrf_conf_params_t p;
    assert(mrf_conf_parse_uri("sip:annc@mrf.net;conf=r1", &p) != 0);
    assert(mrf_conf_parse_uri("sip:conf=r1@mrf.net", &p) == 0);
    printf("PASS: test_policy_allowlists\n");
}

int main(void) {
    printf("=== Running mod_mrf SIP/SDP Unit Tests ===\n"); fflush(stdout);
    test_pa_identity_parsing(); fflush(stdout);
    test_charging_vector_parsing(); fflush(stdout);
    test_sdp_amr_validation(); fflush(stdout);
    test_ivr_uri_parsing(); fflush(stdout);
    test_conf_uri_parsing(); fflush(stdout);
    test_charging_event_building(); fflush(stdout);
    test_ivr_play_kinds(); fflush(stdout);
    test_ivr_rejects_bad_play(); fflush(stdout);
    test_ivr_repeat_capped(); fflush(stdout);
    test_ivr_key_boundary_and_overflow(); fflush(stdout);
    test_conf_rejects_flag_injection(); fflush(stdout);
    test_conf_default_room(); fflush(stdout);
    test_sip_null_and_truncation(); fflush(stdout);
    test_req_uri_builder(); fflush(stdout);
    test_sdp_parsing_is_structural(); fflush(stdout);
    test_charging_vector_edge_cases(); fflush(stdout);
    test_policy_allowlists(); fflush(stdout);
    printf("ALL SIP/SDP TESTS PASSED.\n"); fflush(stdout);
    return 0;
}


