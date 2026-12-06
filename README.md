# mod_mrf

An integrated IMS **Media Resource Function** (MRFC + MRFP) for [FreeSWITCH](https://freeswitch.org/),
implemented as a loadable module. It answers calls arriving on the Mr/Mr' interface from an S-CSCF or
application server, plays announcements or bridges callers into conferences, and emits per-session
charging events for an external billing system.

[![License: GPL v3+](https://img.shields.io/badge/license-GPL--3.0--or--later-blue.svg)](LICENSE)

## Features

| Area | What it does | Reference |
|---|---|---|
| Announcements | `sip:annc@…;play=<file>[;repeat=n]` plays a local sound file, answered before playback | RFC 4240, RFC 5552 |
| Conferencing | `sip:conf=<room>@…[;profile=<p>]` joins a FreeSWITCH conference | 3GPP TS 24.147 |
| IMS headers | Reads `P-Asserted-Identity` and `P-Charging-Vector` (ICID, orig/term IOI) | 3GPP TS 24.229 |
| SDP | Selects AMR-WB / AMR / first offered codec, `octet-align`, `mode-set` | 3GPP TS 26.114 |
| Charging | `mrf::charging_event` custom events: `START`, periodic `INTERIM`, `STOP` | 3GPP TS 32.260 (event data only) |
| Policy | Request-URI validation; files confined to `sound-root`; optional `play-schemes` and conference-profile allowlists | – |
| CLI | `mrf status`, `mrf sessions`, `mrf conf list` | – |

`sip:dialog@…` is handled like an announcement (file playback); VoiceXML dialogs are **not** interpreted.

## Requirements

- FreeSWITCH 1.10.x with development headers (`pkg-config freeswitch`), including `mod_sofia`,
  `mod_dptools`, `mod_conference` and `mod_sndfile`
- GCC/Clang, GNU make, libtool
- For the integration tests only: `sipp` and `python3`

## Build and install

```bash
make                 # builds mod_mrf.la / .libs/mod_mrf.so
sudo make install    # installs into the FreeSWITCH module directory
```

If FreeSWITCH is not under `/usr/local/freeswitch`, set `PKG_CONFIG_PATH` and `FREESWITCH_INCLUDES`
(see the [Makefile](Makefile)). Load the module in `modules.conf.xml`:

```xml
<load module="mod_mrf"/>
```

## Quick configuration

1. **Route Mr calls to the module** (dialplan):

   ```xml
   <extension name="3gpp_mrf_routing">
     <condition field="destination_number" expression="^(annc|dialog|conf.*)$">
       <action application="mrf_exec"/>
       <action application="respond" data="404"/>  <!-- reached only when the request was rejected -->
     </condition>
   </extension>
   ```

2. **Allow only your IMS nodes to reach the MRF.** The module does not authenticate callers, so apply a
   FreeSWITCH ACL (default deny) to the Sofia profile that receives Mr calls. Without it, anyone who can reach the
   SIP port can request playback and conferences that are charged to the identity in their INVITE:

   ```xml
   <!-- conf/autoload_configs/acl.conf.xml -->
   <list name="ims_core" default="deny">
     <node type="allow" cidr="10.20.0.10/32"/>   <!-- S-CSCF / application server -->
   </list>
   <!-- on the Mr Sofia profile -->
   <param name="apply-inbound-acl" value="ims_core"/>
   ```

   Verify with `fs_cli -x "acl 10.20.0.10 ims_core"` (`true`) and a non-listed address (`false`); also firewall
   the SIP port. Details: [User Guide §3.1](docs/USER_GUIDE.md#31-restrict-who-may-send-requests-acl-required).

3. **Keep the full asserted identity** on the Sofia profile that receives the calls. Without it Sofia
   keeps only the user part, and the charged identity is wrong:

   ```xml
   <param name="p-asserted-id-parse" value="verbatim"/>
   ```

4. **(Recommended) set the sound root and restrict what callers can request** in `autoload_configs/mrf.conf.xml`:

   ```xml
   <configuration name="mrf.conf" description="mod_mrf">
     <settings>
       <!-- play= is relative to this directory (default: FreeSWITCH's sounds dir) -->
       <param name="sound-root" value="/var/lib/freeswitch/sounds"/>
       <!-- scheme:// values allowed in play= (tone_stream://, http://, ...); unset = any scheme -->
       <param name="play-schemes" value="tone_stream,local_stream"/>
       <param name="conference-profiles" value="default"/>
       <param name="interim-interval" value="60"/>   <!-- seconds; 0 disables INTERIM events -->
     </settings>
   </configuration>
   ```

   With no `mrf.conf`, `sound-root` defaults to FreeSWITCH's sounds directory and any existing conference
   profile can be requested.

Full details: [User & Configuration Guide](docs/USER_GUIDE.md).

## Request-URI formats

| Service | URI | Constraints |
|---|---|---|
| Announcement | `sip:annc@mrf.example.net;play=en/welcome.wav;repeat=3` | `play=` without `scheme://` is a **relative** file under `sound-root` (default: FreeSWITCH's sounds dir); `file:///abs/path` only inside `sound-root`; any other `scheme://` (`tone_stream://`, `http://`, …) goes straight to `playback`, limited by `play-schemes`; bare absolute paths, `..`, `$ { }`, quotes and whitespace are rejected; the value is percent-decoded once (`%` must be written `%25`); `repeat` is clamped to 1–10 |
| Conference | `sip:conf=room101@mrf.example.net;profile=ultrahd` | room and profile `[A-Za-z0-9_-]` only |

Anything else, or anything outside the `mrf.conf` policy, is answered `404` and is **not** charged.

## Charging events

Subscribe with `fs_cli`: `/events plain CUSTOM mrf::charging_event` (or any ESL client).

| Header | Meaning |
|---|---|
| `P-Asserted-Identity` | Asserted identity; empty if the INVITE had none (no fallback to `From`) |
| `P-Charging-Vector-ICID` / `-Orig-IOI` / `-Term-IOI` | From `P-Charging-Vector`; a local ICID is generated when absent |
| `MRF-Service-Type` | `IVR` or `CONFERENCE` |
| `MRF-Resource-URI` | Full Request-URI |
| `MRF-Audio-Codec` | Codec chosen from the **offered** SDP |
| `MRF-Start-Time` / `MRF-End-Time` | Microsecond timestamps |
| `MRF-Duration-Sec` | Whole seconds so far (floored) |
| `MRF-Result` | `OK`, or `FAILED` (answer, playback or conference application failed) |
| `MRF-Event-Type` | `START` when answered, `INTERIM` every `interim-interval` s, `STOP` at the end |

The module only produces events; mapping them to Ro/Rf is left to your billing integration.

## CLI

```
fs_cli> mrf status
fs_cli> mrf sessions       # Active MRF Sessions: 2 (IVR: 1, Conference: 1)
fs_cli> mrf conf list      # Active MRF Conference Sessions: 1
```

## Testing

```bash
make test              # unit tests, no FreeSWITCH needed
make test-integration  # boots a private FreeSWITCH + sipp (SIP 5095, ESL 8031)
```

The integration suite drives announcement, conference and rejected-URI calls and asserts on the SIP
responses, the log, the `mrf` CLI and the captured charging events. It uses its own module directory
and ports and never touches an installed module.

## Known limitations

- `MRF-Audio-Codec` reports the offered codec, not the finally negotiated one.
- `MRF-Duration-Sec` is floored to whole seconds; rounding policy belongs to the billing system.
- Only file playback is implemented for announcements/dialogs (no VoiceXML, no DTMF collection).
- Policy is read when the module loads; reload the module to apply `mrf.conf` changes.

## Project layout

```
src/        module sources (mod_mrf.c entry points; mrf_sip, mrf_ivr, mrf_conference, mrf_charging)
tests/      unit tests (test_mrf.c) and the sipp/ESL integration suite
docs/       user guide, deployment guide, technical implementation notes
```

## Documentation

- [User & Configuration Guide](docs/USER_GUIDE.md): dialplan, Sofia profile, `mrf.conf`, URI formats, CLI, events
- [Deployment & Installation Guide](docs/DEPLOYMENT.md): prerequisites, build, install, troubleshooting
- [Technical Implementation](docs/TECHNICAL_IMPLEMENTATION.md): components, data structures, sequence diagrams
- [Specification notes](docs/mrf.md): standards coverage
- [Changelog](CHANGELOG.md) · [Contributing](CONTRIBUTING.md) · [Security policy](SECURITY.md)

## License

GPL-3.0-or-later, see [LICENSE](LICENSE). Copyright (C) 2026 Protocol Hermit.
