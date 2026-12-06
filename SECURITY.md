# Security policy

## Reporting a vulnerability

Please do not open a public issue for security problems. Use GitHub's private
**Security advisories** ("Report a vulnerability") on this repository and include the FreeSWITCH
version, a minimal INVITE that reproduces the problem and the impact you expect.

## Threat model

The Request-URI and SIP headers reaching `mrf_exec` come from the IMS core but may carry
user-influenced content. mod_mrf therefore:

- percent-decodes `play=` once and rejects whitespace, control characters and FreeSWITCH variable/API syntax
  (`$ { } ` ' " \`) in every form;
- confines file playback (relative paths and `file://`) to `sound-root`, also after symlink resolution;
- passes other `scheme://` values (`tone_stream://`, `http://`, ...) to `playback` unchanged. **These bypass
  `sound-root`**: an `http://` value makes FreeSWITCH fetch a caller-chosen URL, and `file_string://` can read any
  path FreeSWITCH can. Set `play-schemes` to the schemes you actually need (for example `tone_stream`);
- restricts conference room and profile names to `[A-Za-z0-9_-]` so callers cannot inject PIN or flag
  syntax, optionally restricted to `conference-profiles`;
- bounds `repeat=` (1-10);
- does not charge rejected requests and never bills a caller-controlled identity (no `From` fallback).

**Access control is not built into the module.** mod_mrf does not authenticate callers; it relies on FreeSWITCH
to decide who may send requests. When you run it as an MRF you **must** add a FreeSWITCH ACL
(`apply-inbound-acl` on the Mr Sofia profile, list with `default="deny"`) that allows only your legitimate IMS
nodes (S-CSCF, IBCF, application servers), and firewall the SIP port as well. See
[docs/USER_GUIDE.md §3.1](docs/USER_GUIDE.md#31-restrict-who-may-send-requests-acl-required).

Deployment advice: only expose the Mr profile to trusted IMS elements (ACL + firewall), set `sound-root` to a
directory holding only announcement files, set `play-schemes` and `conference-profiles`, and keep `p-asserted-id-parse=verbatim` on that profile.

## Supported versions

Fixes are made on the default branch.
