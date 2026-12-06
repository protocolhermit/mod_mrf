# `mod_mrf` Deployment & Installation Guide

**Document Type:** Tutorial & Deployment Recipe (Diátaxis Framework)  
**Target Audience:** DevOps Engineers, Systems Administrators, Telecom Deployment Technicians  
**Module Name:** `mod_mrf` (`mod_mrf.so`)  

---

## 1. System Requirements & Prerequisites

### 1.1 Operating System Requirements
* **OS:** Linux (Debian 11/12, Ubuntu 20.04/22.04 LTS, RHEL/Rocky Linux 9)
* **Architecture:** x86_64 or ARM64

### 1.2 Software Dependencies
* **FreeSWITCH Version:** 1.10.x or higher (with development headers installed)
* **Compiler:** GCC 9+ or Clang 10+
* **Build Tools:** `make`, `pkg-config`
* **FreeSWITCH Headers:** Installed in `/usr/include/freeswitch` or `/usr/local/freeswitch/include`

---

## 2. Compiling `mod_mrf` from Source

### Step 1: Clone or Navigate to Module Repository
```bash
cd mod_mrf
```

### Step 2: Run Unit Tests
Before compiling the production binary, run the standalone test suite to verify all SIP/SDP parsers and charging generators pass:

```bash
make clean
make test_mrf
./test_mrf
```

For an end-to-end check against a real FreeSWITCH (SIP calls via `sipp`, charging events over ESL), run
`make test-integration` after `make`. It uses its own module directory and ports and does not touch the installed module.

#### Expected Output:
```
=== Running mod_mrf SIP/SDP Unit Tests ===
PASS: test_pa_identity_parsing
PASS: test_charging_vector_parsing
PASS: test_sdp_amr_validation
PASS: test_ivr_uri_parsing
PASS: test_conf_uri_parsing
DEBUG: Emitted STOP mrf::charging_event charging event for ICID: icid-12345
PASS: test_charging_event_building
PASS: test_ivr_rejects_bad_play
PASS: test_ivr_repeat_capped
PASS: test_ivr_key_boundary_and_overflow
PASS: test_conf_rejects_flag_injection
PASS: test_conf_default_room
PASS: test_sip_null_and_truncation
PASS: test_req_uri_builder
PASS: test_sdp_parsing_is_structural
PASS: test_charging_vector_edge_cases
PASS: test_policy_allowlists
ALL SIP/SDP TESTS PASSED.
```

### Step 3: Build `mod_mrf.so`
Compile the shared object module:

```bash
make
```

Upon success, `mod_mrf.so` will be created in the repository root directory.

---

## 3. Installing `mod_mrf.so` into FreeSWITCH

### Step 1: Copy Shared Object to FreeSWITCH Modules Directory

Identify your FreeSWITCH module installation directory (typically `/usr/lib/freeswitch/mod` or `/usr/local/freeswitch/mod`):

```bash
sudo cp mod_mrf.so /usr/lib/freeswitch/mod/
# OR for custom installs:
sudo cp mod_mrf.so /usr/local/freeswitch/mod/
```

### Step 2: Set Proper File Permissions
```bash
sudo chmod 755 /usr/lib/freeswitch/mod/mod_mrf.so
sudo chown root:root /usr/lib/freeswitch/mod/mod_mrf.so
```

### Step 3: Configure Automatic Module Loading (`modules.conf.xml`)

Edit `conf/autoload_configs/modules.conf.xml` to automatically load `mod_mrf` on FreeSWITCH startup:

```xml
<configuration name="modules.conf" description="Modules">
  <modules>
    <!-- Add mod_mrf -->
    <load module="mod_mrf"/>
  </modules>
</configuration>
```

---

## 4. Runtime Loading & Verification

### Step 1: Load Module via `fs_cli`
If FreeSWITCH is already running, load the module dynamically using `fs_cli`:

```bash
fs_cli -x "load mod_mrf"
```

#### Expected Output:
```
+OK Reloading module mod_mrf
2026-08-31 18:00:00.000000 [INFO] mod_mrf.c:99 mod_mrf loaded successfully.
```

### Step 2: Verify Module Status
Check the status using the `mrf status` CLI command:

```bash
fs_cli -x "mrf status"
```

#### Expected Output:
```
+OK mod_mrf Release 19 (MRFC/MRFP Integrated) Active
```

---

## 5. Troubleshooting & Diagnostics

| Symptom | Cause | Solution |
| :--- | :--- | :--- |
| `error: unknown type name 'size_t'` during build | Missing `<stddef.h>` include | Ensure `#include <stddef.h>` is present in header files. |
| `Cannot open shared object file` on `load mod_mrf` | `mod_mrf.so` placed in incorrect directory | Verify module path using `fs_cli -x "global_getvar mod_dir"`. |
| `mrf_exec` not executed on incoming call | Missing dialplan rule | Ensure `00_mrf.xml` dialplan rule matches `destination_number`. |
| Charging events not received on ESL | ESL client not subscribed to subclass | Run `/events plain CUSTOM mrf::charging_event` in ESL client. |
