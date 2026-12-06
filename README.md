# mod_mrf: Integrated 3GPP Media Resource Function (MRFC/MRFP)

`mod_mrf` is a custom FreeSWITCH module implementing an integrated 3GPP Release 19 MRF.

## Key Features
- **3GPP TS 24.229:** Parsed `P-Asserted-Identity` and `P-Charging-Vector` (ICID, Orig-IOI, Term-IOI).
- **3GPP TS 26.114:** SDP AMR/AMR-WB `octet-align=1` and `mode-set` verification.
- **RFC 4240 / RFC 5552:** IVR and Announcement URI resolution (`sip:annc@...`, `sip:dialog@...`).
- **3GPP TS 24.147:** Multi-party conference bridging (`sip:conf=...`).
- **3GPP TS 32.260:** Custom charging telemetry event generation (`mrf::charging_event`).

## Architecture Overview
`mod_mrf` integrates both the Media Resource Function Controller (MRFC) signaling logic and Media Resource Function Processor (MRFP) media stream control inside FreeSWITCH.

```
                    +------------------------------------+
                    |        3GPP IMS Core Network       |
                    +------------------------------------+
                                      |
                                  SIP / SDP
                                      v
                    +------------------------------------+
                    |        FreeSWITCH Core             |
                    +------------------------------------+
                                      |
                                      v
                    +------------------------------------+
                    |              mod_mrf               |
                    |  +------------------------------+  |
                    |  | SIP/SDP Parser (TS 24.229)   |  |
                    |  +------------------------------+  |
                    |  | IVR Engine (RFC 4240/5552)   |  |
                    |  +------------------------------+  |
                    |  | Conf Engine (TS 24.147)      |  |
                    |  +------------------------------+  |
                    |  | Charging Engine (TS 32.260)  |  |
                    |  +------------------------------+  |
                    +------------------------------------+
```

## Source Code Organization
- `src/mod_mrf.h` / `src/mod_mrf.c`: FreeSWITCH module entry points, CLI command interfaces (`mrf`), and dialplan application (`mrf_exec`).
- `src/mrf_sip.h` / `src/mrf_sip.c`: SIP header parsing (`P-Asserted-Identity`, `P-Charging-Vector`) and SDP AMR/AMR-WB validation.
- `src/mrf_ivr.h` / `src/mrf_ivr.c`: RFC 4240/5552 URI parsing for announcement (`sip:annc@`) and IVR dialog services (`sip:dialog@`).
- `src/mrf_conference.h` / `src/mrf_conference.c`: 3GPP TS 24.147 conference URI parsing (`sip:conf=`).
- `src/mrf_charging.h` / `src/mrf_charging.c`: 3GPP TS 32.260 charging telemetry event data building (`mrf::charging_event`).
- `tests/test_mrf.c`: Standalone test suite verifying SIP header parsing, SDP AMR verification, URI resolution, and charging telemetry event creation.

## Documentation (Diátaxis Framework)
- 📘 [**Technical Architecture & Implementation Specification**](docs/TECHNICAL_IMPLEMENTATION.md) — Technical deep-dive, C component breakdown, memory structures, and sequence diagrams.
- 📗 [**User & Configuration Guide**](docs/USER_GUIDE.md) — FreeSWITCH XML dialplan configuration, Sofia SIP profile integration, Request-URI formats, CLI API reference, and ESL charging telemetry events.
- 📙 [**Deployment & Installation Guide**](docs/DEPLOYMENT.md) — Prerequisites, step-by-step compilation, unit test execution, shared library installation, and troubleshooting recipes.

## Building & Testing
```bash
make test_mrf
./test_mrf
make
```

Unit tests (`make test`) need no FreeSWITCH. The SIP integration suite (`make test-integration`, needs
FreeSWITCH under `/usr/local/freeswitch` and `sipp`) boots a private FreeSWITCH on SIP port 5095 / ESL port 8031,
drives announcement, conference and rejected-URI calls, and asserts on the `mrf::charging_event` captured over ESL.

To clean build artifacts:
```bash
make clean
```
