# Contributing

Thanks for helping improve mod_mrf.

## Getting set up

```bash
make test               # unit tests; needs only a C compiler and make
make && make test-integration   # needs FreeSWITCH (default /usr/local/freeswitch) and sipp
```

## Guidelines

- Keep the parsing code in `src/mrf_*.c` free of FreeSWITCH calls so it stays unit-testable; only
  `src/mod_mrf.c` and the `switch_*` branch of `mrf_charging.c` talk to FreeSWITCH.
- Treat everything from the Request-URI and SIP headers as untrusted input: validate, never silently truncate.
- Add a test with each change, including a negative test for anything that parses input. Write the failing
  test first.
- The build uses `-Wall -Werror`; keep it warning-free.
- Update `docs/` and `CHANGELOG.md` when behavior changes.
- One logical change per commit. Use conventional prefixes (`feat:`, `fix:`, `docs:`, `test:`, `refactor:`, `build:`).
- New files carry the SPDX header used in `src/`. Contributions are accepted under GPL-3.0-or-later.

## Reporting bugs

Open an issue with the FreeSWITCH version, the Request-URI used, the relevant log lines and the
`mrf::charging_event` output if charging is involved. For vulnerabilities see [SECURITY.md](SECURITY.md).
