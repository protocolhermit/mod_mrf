# Changelog

All notable changes to this project are documented here. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/).

## [0.2.0] - 2026-12-06

### Changed (breaking)
- Plain `play=` values (no `scheme://`) are now **relative** paths resolved under `sound-root` (default: FreeSWITCH's
  sounds directory); bare absolute paths are rejected. Request-URIs that used absolute paths must be updated.
- `file://<absolute path>` is accepted only when the path is inside `sound-root`.
- Files whose real path (after following symlinks) is outside `sound-root` are rejected.
- `play=` is percent-decoded once before validation (`%` must be sent as `%25`).

### Documentation
- Added the requirement to restrict the Mr Sofia profile with a FreeSWITCH ACL (default deny, only legitimate IMS
  nodes) to the README, user guide (§3.1), deployment guide and security policy. The integration suite now proves the
  ACL works (a profile with an empty allow-list answers `403`, requests are not charged, `acl` API checks).

### Added
- Other `scheme://` values (`tone_stream://`, `local_stream://`, `http://`, ...) are passed to `playback`; the new
  optional `play-schemes` setting in `mrf.conf` restricts which schemes are allowed. They are not confined to
  `sound-root`; see [SECURITY.md](SECURITY.md).

## [0.1.0] - 2026-12-06

First public release.

### Added
- Module core: SIP/SDP parsing, announcement (RFC 4240) and conference (TS 24.147) URI handling, charging event generation.
- `START` / periodic `INTERIM` / `STOP` charging events (`MRF-Event-Type`), with `MRF-Result` (`OK`/`FAILED`).
- `mrf.conf`: `sound-root`, `conference-profiles` allowlists and `interim-interval`.
- Live counters behind `mrf sessions` and `mrf conf list`.
- sipp + ESL integration suite (`make test-integration`) and negative unit tests.
- GPL-3.0-or-later `LICENSE`, SPDX headers, contributing and security documents.

### Changed
- Request-URI is rebuilt from `sip_req_user` / `sip_req_host` / `sip_req_params`.
- IVR calls are answered before playback; playback no longer depends on inbound RTP.
- SDP codec selection parses the first `m=audio` section structurally.
- `P-Asserted-Identity` is read without falling back to caller-controlled fields.
- Charging events no longer duplicate `Event-Name` / `Event-Subclass`.
- Objects are rebuilt when any header changes.

### Fixed
- `play=` could point at any scheme or path; conference room names could inject PIN/flags.
- `repeat=` was unbounded.
- Rejected requests were charged.
- An announcement URI carrying a stray `conf=` was dispatched as a conference.

### Security
- Request-URI validation and optional allowlists; see [SECURITY.md](SECURITY.md).
