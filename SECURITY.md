# Security policy

## Reporting a vulnerability

Please do not open a public issue for security problems. Use GitHub's private
**Security advisories** ("Report a vulnerability") on this repository and include the FreeSWITCH
version, a minimal INVITE that reproduces the problem and the impact you expect.

## Threat model

The Request-URI and SIP headers reaching `mrf_exec` come from the IMS core but may carry
user-influenced content. mod_mrf therefore:

- accepts only *relative* `play=` paths (no absolute paths, no schemes, no `..`, no FreeSWITCH variable/API
  syntax), resolved under `sound-root` and checked after symlink resolution so files cannot escape it;
- restricts conference room and profile names to `[A-Za-z0-9_-]` so callers cannot inject PIN or flag
  syntax, optionally restricted to `conference-profiles`;
- bounds `repeat=` (1-10);
- does not charge rejected requests and never bills a caller-controlled identity (no `From` fallback).

Deployment advice: only expose the Mr profile to trusted IMS elements, set `sound-root` to a
directory holding only announcement files, set `conference-profiles`, and keep `p-asserted-id-parse=verbatim` on that profile.

## Supported versions

Fixes are made on the default branch.
