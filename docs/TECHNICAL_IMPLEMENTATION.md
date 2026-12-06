# `mod_mrf` Technical Architecture & Implementation Specification

**Document Type:** Explanation & Technical Reference (Diátaxis Framework)  
**Target Audience:** Core Telecom Engineers, C Software Developers, System Architects  
**Standards Compliance:** 3GPP Release 19 (TS 23.228, TS 24.229, TS 24.147, TS 26.114, TS 32.260), IETF RFC 4240, RFC 5552  

---

## 1. Executive Summary & Architecture Overview

`mod_mrf` is a native C module built for the FreeSWITCH Communications Platform. It implements an integrated 3GPP Media Resource Function (MRF). 

In traditional 3GPP LTE/5G IMS architectures, the MRF is split into two physical or logical nodes:
* **MRFC (Media Resource Function Controller):** Handles SIP signaling over the Mr interface (TS 24.229) and controls the processor over H.248 (Megaco) / Mp interface (TS 23.333).
* **MRFP (Media Resource Function Processor):** Processes media streams, mixes multi-party audio, and renders IVR prompts.

`mod_mrf` consolidates the **MRFC** and **MRFP** within a single FreeSWITCH process. By eliminating the external H.248 Mp interface, session control and media manipulation occur inside high-performance C memory structures, reducing call setup latency and network complexity.

```
                  +---------------------------------------------------+
                  |            3GPP IMS Core (S-CSCF / AS)            |
                  +---------------------------------------------------+
                                            │
                                            │ SIP INVITE (Mr Interface)
                                            ▼
                  +---------------------------------------------------+
                  |                 FreeSWITCH Core                   |
                  |  +---------------------------------------------+  |
                  |  |      Sofia SIP Stack (mod_sofia)            |  |
                  |  +---------------------------------------------+  |
                  |                         │                         |
                  |                         ▼                         |
                  |  +---------------------------------------------+  |
                  |  |             mod_mrf.so (C Core)             |  |
                  |  |  +---------------------------------------+  |  |
                  |  |  | 1. SIP/SDP Parser (TS 24.229/26.114)   |  |  |
                  |  |  | 2. IVR Resolver (RFC 4240/5552)         |  |  |
                  |  |  | 3. Conference Resolver (TS 24.147)     |  |  |
                  |  |  | 4. Charging Generator (TS 32.260)      |  |  |
                  |  |  +---------------------------------------+  |  |
                  |  +---------------------------------------------+  |
                  |           │                           │           |
                  |           ▼                           ▼           |
                  |  +------------------+     +--------------------+  |
                  |  | mod_dptools (IVR) |     | mod_conference     |  |
                  |  +------------------+     +--------------------+  |
                  +---------------------------------------------------+
```

---

## 2. Component Layout & Module Structure

The codebase lives in `mod_mrf` and is organized into decoupled functional translation units:

```
mod_mrf/
├── Makefile                        # Build system configuration
├── README.md                       # High-level overview
├── docs/
│   ├── TECHNICAL_IMPLEMENTATION.md # Technical Architecture Deep-Dive (This File)
│   ├── USER_GUIDE.md               # Configuration & XML Dialplan Guide
│   └── DEPLOYMENT.md               # Compilation & Deployment Recipe
├── src/
│   ├── mod_mrf.h                   # Core headers, data structures, and macros
│   ├── mod_mrf.c                   # Module lifecycle & FreeSWITCH channel execution
│   ├── mrf_sip.h / mrf_sip.c       # TS 24.229 SIP header & TS 26.114 SDP AMR validation
│   ├── mrf_ivr.h / mrf_ivr.c       # RFC 4240 / RFC 5552 IVR & announcement parser
│   ├── mrf_conference.h / .c       # TS 24.147 Multi-party conferencing resolver
│   └── mrf_charging.h / .c     # TS 32.260 Telemetry builder & event emitter
└── tests/
    └── test_mrf.c                  # Standalone C unit test runner
```

---

## 3. Detailed Data Structures & Memory Management

### 3.1 Session State (`mrf_session_t`)
Each call handled by `mod_mrf` allocates an `mrf_session_t` object using FreeSWITCH's memory pool (`switch_core_session_alloc`). This guarantees automatic memory reclamation upon call teardown without manual `free()` calls.

```c
typedef enum {
    MRF_SERVICE_UNKNOWN = 0,
    MRF_SERVICE_IVR,
    MRF_SERVICE_CONFERENCE
} mrf_service_type_t;

typedef struct {
    uint8_t octet_aligned;
    char mode_set[64];
    uint32_t payload_type;
    char codec_name[32];
} mrf_codec_params_t;

typedef struct {
    switch_core_session_t *fs_session;
    char *pa_identity;        /* 3GPP P-Asserted-Identity */
    char *icid;               /* IMS Charging Identifier */
    char *orig_ioi;           /* Originating Inter-Operator Identifier */
    char *term_ioi;           /* Terminating Inter-Operator Identifier */
    mrf_service_type_t service_type;
    char *resource_uri;       /* Request-URI */
    mrf_codec_params_t codec_params;
    switch_time_t start_time; /* Microsecond epoch */
    switch_time_t answer_time;
    switch_time_t end_time;
} mrf_session_t;
```

---

## 4. Deep-Dive Subsystem Mechanics

### 4.1 SIP & SDP Parsing Subsystem (`mrf_sip.c`)

1. **`P-Asserted-Identity` Extraction (`mrf_sip_parse_pa_identity`)**:
   * Scans string for `<` and `>` angle brackets. Extracts the enclosed URI (`sip:user@domain`).
   * Reads the `sip_P-Asserted-Identity` channel variable. There is deliberately **no fallback** to `From` or
     `caller_id_number` (caller-controlled, so not billable); an absent PAI yields an empty identity.
   * Requires `p-asserted-id-parse=verbatim` on the Sofia profile; the default keeps only the user part.

2. **`P-Charging-Vector` Extraction (`mrf_sip_parse_charging_vector`)**:
   * Parses key-value pairs: `icid-value=`, `orig-ioi=`, `term-ioi=`.
   * Unquotes parameter strings when delimited by `"` quotes.
   * **Fallback Logic:** If `icid-value` is empty or missing, `mod_mrf.c` auto-generates a fallback ICID formatted as `mrf-local-<session_uuid>`.

3. **SDP AMR/AMR-WB Parameter Validation (`mrf_sip_validate_sdp_amr`)**:
   * Parses only the first `m=audio` section (other media and session-level lines are ignored). Selects the offered
     payload by `a=rtpmap` encoding name: `AMR-WB` first, then `AMR`, otherwise the first listed payload (static
     payload types without `rtpmap` map to PCMU/PCMA/G722/G729). `MRF-Audio-Codec` is therefore the codec from the
     offer, not the one FreeSWITCH finally negotiated. Returns -1 when there is no audio section.
   * Reads that payload's own `a=fmtp` line:
     * `octet-align`: `1` marks octet-aligned mode (3GPP TS 26.114).
     * `mode-set`: Active codec rate set, trimmed at `;` or whitespace (e.g., `0,1,2`).
   * Reports the selected `payload_type` in `mrf_codec_params_t`.

### 4.2 RFC 4240 IVR & Announcement Subsystem (`mrf_ivr.c`)

Processes URI patterns matching `sip:annc@...` and `sip:dialog@...`:
* **Request-URI source**: the module rebuilds `sip:<sip_req_user>@<sip_req_host>;<sip_req_params>` (`destination_number`
  holds only the user part and `sip_req_uri` has no scheme or parameters).
* **`play=` parsing** (`mrf_ivr_parse_uri`): the value is percent-decoded once (malformed escapes and `%00` rejected), then
  screened: whitespace/control characters and `$ { } ` ' " \` are rejected in every form (FreeSWITCH variable/API
  injection). Over-long values are rejected, not truncated. Three kinds (`mrf_play_kind_t`):
  * `MRF_PLAY_FILE_REL` (no `scheme://`): relative path; segments `[A-Za-z0-9._+@,~-]`, no `.`/`..`/empty segment, no `:`.
  * `MRF_PLAY_FILE_ABS` (`file://` + absolute path, same segment rules).
  * `MRF_PLAY_STREAM` (any other `scheme://value`): kept verbatim; `scheme` holds the lower-cased scheme.
* **Policy** (`mrf_resolve_play` in `mod_mrf.c`): FILE_REL is joined to `sound-root` by `mrf_ivr_resolve`; FILE_ABS must be
  inside `sound-root`. For a file that exists, `realpath()` of file and root must agree (`mrf_ivr_path_allowed`:
  whole-directory match), so a symlink in the root cannot escape it; a missing file is passed to `playback`, which
  reports it (`MRF-Result: FAILED`). `sound-root` comes from `mrf.conf`, default `SWITCH_GLOBAL_dirs.sounds_dir`.
  STREAM values are checked only against the optional `play-schemes` list (`mrf_ivr_scheme_allowed`) and then handed to
  `playback` unchanged, so `sound-root` does not constrain them (this includes `file_string://` and `http://`).
* **Repetition (`repeat=`)**: Parsed with `strtol` and clamped to 1-10 (default 1).
* **Answer / pacing**: the channel is answered before playback (`answer_time` is set), `timer_name=soft` is set if unset
  so playback does not depend on inbound RTP, and the repeat loop stops on the first playback failure.
* Keys match only at a parameter boundary (`xplay=` is not `play=`).

### 4.3 3GPP TS 24.147 Conferencing Subsystem (`mrf_conference.c`)

Processes conference URIs matching `sip:conf=...` or `sip:conf@...`:
* **Room ID (`conf=`)**: Isolates target conference room identifier (e.g., `room999`). Restricted to `[A-Za-z0-9_-]`
  so callers cannot inject the conference app's `+pin+flags{...}` syntax.
* **Profile Name (`profile=`)**: Requested audio mix profile (e.g., `ultrahd`), same character set. Defaults to `"default"`.
  Optionally restricted to the `conference-profiles` allowlist in `mrf.conf` (see `mrf_conf_profile_allowed`).
  A conference URI must start with `sip:conf=` or `sip:conf@`; a stray `conf=` on an announcement URI is ignored.
* **FreeSWITCH Handoff**: Formats room arguments as `room_id@profile_name` when executing FreeSWITCH's `conference` application.

### 4.4 TS 32.260 Charging & Event Telemetry (`mrf_charging.c`)

Generates structured telemetry for online (Ro) / offline (Rf) charging systems:
* Builds an array of 12 event headers (`Event-Name: CUSTOM` and `Event-Subclass: mrf::charging_event` are set by
  FreeSWITCH itself and are not added again):
  1. `P-Asserted-Identity`: Asserted identity (empty if the INVITE had none)
  2. `P-Charging-Vector-ICID`: IMS Charging Identifier
  3. `P-Charging-Vector-Orig-IOI`: Originating IOI
  4. `P-Charging-Vector-Term-IOI`: Terminating IOI
  5. `MRF-Service-Type`: `IVR` or `CONFERENCE`
  6. `MRF-Resource-URI`: Full Request-URI
  7. `MRF-Audio-Codec`: Codec selected from the offered SDP (`AMR-WB`, `AMR`, or the first offered payload, e.g. `PCMU`)
  8. `MRF-Start-Time`: Start epoch timestamp (microseconds)
  9. `MRF-End-Time`: End epoch timestamp (microseconds)
  10. `MRF-Duration-Sec`: Total session duration integer
  11. `MRF-Result`: `OK`, or `FAILED` if answer/playback ("FILE NOT FOUND", errors)/conference did not succeed
  12. `MRF-Event-Type`: `START` (answered), `INTERIM` (periodic) or `STOP` (ended)
* START and STOP per charged session, plus INTERIM every `interim-interval` seconds (default 60, 0 disables). None of
  these when the Request-URI is not recognised, fails validation or is rejected by the `mrf.conf` policy.
* **Interim mechanism**: the session thread is blocked inside `playback`/`conference`, so a core-scheduler task
  (`mrf_interim_task`) emits INTERIM. It finds the session by UUID, reads the `mrf_session_t` from channel private data,
  and re-arms itself via `task->repeat`; it stops once the session is gone or `done` is set. A per-session mutex
  serialises START/INTERIM/STOP, and STOP sets `done`, so an INTERIM can never follow STOP.
* Dispatches event into FreeSWITCH event bus using `switch_event_create_subclass()` and `switch_event_fire()`.

---

## 5. Execution Flow Sequence Diagram

```mermaid
sequenceDiagram
    autonumber
    participant S_CSCF as 3GPP S-CSCF / AS
    participant Sofia as mod_sofia (SIP Stack)
    participant MRF as mod_mrf (mrf_exec)
    participant FS_Core as FreeSWITCH Media Core
    participant EventBus as FreeSWITCH Event Bus (ESL)

    S_CSCF->>Sofia: SIP INVITE (Request-URI, P-Asserted-ID, P-Charging-Vector, SDP)
    Sofia->>MRF: Execute mrf_exec application
    MRF->>MRF: Allocate mrf_session_t from pool
    MRF->>MRF: Parse P-Asserted-ID & P-Charging-Vector (Generate fallback ICID if needed)
    MRF->>MRF: Validate SDP AMR/AMR-WB (octet-align=1, mode-set)
    alt IVR Request (sip:annc@...)
        MRF->>FS_Core: switch_core_session_execute_application("playback", file_path)
        FS_Core-->>MRF: Playback Completed
    else Conference Request (sip:conf=...)
        MRF->>FS_Core: switch_core_session_execute_application("conference", room_id@profile)
        FS_Core-->>MRF: Conference Ended / Hangup
    end
    MRF->>MRF: Calculate duration & timestamp markers
    MRF->>EventBus: Fire custom event (mrf::charging_event)
    Sofia-->>S_CSCF: 200 OK / BYE
```

---

## 6. Build & Test Environment Portability

To allow standalone unit testing in developer environments where FreeSWITCH headers are absent, `mod_mrf.h` uses preprocessor guards:

```c
#if __has_include(<switch.h>)
#include <switch.h>
#else
/* Fallback type definitions and macro stubs for standalone testing */
#endif
```

This allows `make test_mrf` to compile cleanly with `-Wall -Werror` on standard Linux machines using GCC or Clang.
