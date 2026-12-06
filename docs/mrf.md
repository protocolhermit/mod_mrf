# mod_mrf Technical Documentation

`mod_mrf` is a custom FreeSWITCH module implementing an integrated 3GPP Release 19 Media Resource Function (MRFC/MRFP) for IP Multimedia Subsystem (IMS) networks.

## Overview & Standards Conformance

- **3GPP TS 24.229:** IP Multimedia Call Control Protocol based on SIP and SDP. `mod_mrf` parses P-Header extensions including `P-Asserted-Identity` and `P-Charging-Vector` (`icid-value`, `orig-ioi`, `term-ioi`).
- **3GPP TS 26.114:** IP Multimedia Subsystem (IMS); Multimedia Telephony; Media handling and interaction. Validates AMR and AMR-WB codec negotiated attributes (`octet-align=1`, `mode-set`).
- **RFC 4240 / RFC 5552:** Basic Network Media Services with SIP; SIP Interface to VoiceXML Media Server. Resolves announcement (`sip:annc@...`) and interactive dialog (`sip:dialog@...`) URIs with `play=` and `repeat=` parameter extraction.
- **3GPP TS 24.147:** Conferencing using the IP Multimedia (IM) Core Network (CN) subsystem. Resolves multi-party conference URI parameters (`sip:conf=...`).
- **3GPP TS 32.260:** Telecommunication management; Charging management; IP Multimedia Subsystem (IMS) charging. Emits custom charging telemetry events (`mrf::charging_event`).

---

## Dialplan Integration Example

To route incoming IMS SIP calls to `mod_mrf`, configure your FreeSWITCH dialplan XML as follows:

```xml
<extension name="mrf_service">
  <condition field="destination_number" expression="^(annc|conf|dialog)$">
    <action application="mrf_exec"/>
  </condition>
</extension>
```

### Execution Flow
1. **Channel Initialization:** When an incoming call matches destination pattern `annc`, `conf`, or `dialog`, FreeSWITCH executes the `mrf_exec` application on the channel.
2. **SIP Header & SDP Extraction:** `mod_mrf` extracts `P-Asserted-Identity`, `P-Charging-Vector` (ICID, Orig-IOI, Term-IOI), and validates SDP audio codec parameters.
3. **URI Resolution:** The target SIP Request-URI is evaluated to determine whether an announcement (IVR) or conference session is requested.
4. **Charging Event Emission:** Upon session completion, `mod_mrf` generates a `mrf::charging_event` FreeSWITCH custom event populated with 3GPP telemetry headers.

---

## API Commands

`mod_mrf` exposes CLI commands via the `mrf` API prefix in FreeSWITCH.

### Command Reference

| Command | Description | Example Output |
| :--- | :--- | :--- |
| `mrf status` | Reports operational status and 3GPP release version of `mod_mrf`. | `+OK mod_mrf Release 19 (MRFC/MRFP Integrated) Active` |
| `mrf sessions` | Displays live MRF sessions, by service type. | `Active MRF Sessions: 2 (IVR: 1, Conference: 1)` |
| `mrf conf list` | Displays live MRF conference sessions (callers, not rooms). | `Active MRF Conference Sessions: 1` |

### CLI Usage Example
```bash
freeswitch@localhost> mrf status
+OK mod_mrf Release 19 (MRFC/MRFP Integrated) Active

freeswitch@localhost> mrf sessions
Active MRF Sessions: 2 (IVR: 1, Conference: 1)

freeswitch@localhost> mrf conf list
Active MRF Conference Sessions: 1
```

---

## Technical Specifications

### SIP & SDP Parsing Functions

- `mrf_sip_parse_pa_identity(const char *header_val, char *out_identity, size_t max_len)`
  Parses angle-bracketed identity URIs from `P-Asserted-Identity` headers (e.g. `<sip:alice@ims.mnc001.mcc001.3gppnetwork.org>`).

- `mrf_sip_parse_charging_vector(const char *header_val, char *out_icid, size_t icid_len, char *out_orig_ioi, size_t orig_len, char *out_term_ioi, size_t term_len)`
  Extracts `icid-value`, `orig-ioi`, and `term-ioi` parameters from `P-Charging-Vector` headers.

- `mrf_sip_validate_sdp_amr(const char *sdp_body, mrf_codec_params_t *out_params)`
  Inspects SDP payload lines for `AMR` / `AMR-WB` codec definitions, checking `octet-align` settings and `mode-set` configurations.

### Media URI Resolution Functions

- `mrf_ivr_parse_uri(const char *uri, mrf_ivr_params_t *out_params)`
  Parses RFC 4240 / RFC 5552 URIs (`sip:annc@...`, `sip:dialog@...`), extracting audio file paths (`play=...`) and iteration counts (`repeat=...`).

- `mrf_conf_parse_uri(const char *uri, mrf_conf_params_t *out_params)`
  Parses 3GPP TS 24.147 conference URIs (`sip:conf=room_id@...`), extracting room identifiers and optional profile names.

### Telemetry & Charging Integration

- `mrf_charging_build_event_headers(const mrf_session_t *session, mrf_charging_event_data_t *out_data)`
  Constructs key-value header arrays for custom FreeSWITCH event `mrf::charging_event` containing:
  - (`Event-Name: CUSTOM` / `Event-Subclass: mrf::charging_event` are set by FreeSWITCH, not added again)
  - `P-Asserted-Identity` (needs `p-asserted-id-parse=verbatim`; no fallback to From/caller-id)
  - `P-Charging-Vector-ICID`
  - `P-Charging-Vector-Orig-IOI`
  - `P-Charging-Vector-Term-IOI`
  - `MRF-Service-Type` (`IVR` or `CONFERENCE`)
  - `MRF-Resource-URI`
  - `MRF-Audio-Codec`
  - `MRF-Result` (`OK`/`FAILED`) and `MRF-Event-Type` (`START`/`STOP`)
