# `mod_mrf` User & Configuration Guide

**Document Type:** How-To Guide & Reference (Diátaxis Framework)  
**Target Audience:** IMS System Administrators, Telecom Engineers, FreeSWITCH Dialplan Authors  
**Module Name:** `mod_mrf`  

---

## 1. Overview

`mod_mrf` allows FreeSWITCH to operate as an integrated 3GPP Media Resource Function (MRF). It provides automated parsing of IMS SIP headers (`P-Asserted-Identity`, `P-Charging-Vector`), enforcement of 3GPP MTSI AMR/AMR-WB audio codecs, RFC 4240 announcement playback, TS 24.147 audio conferencing, and TS 32.260 charging telemetry generation.

This guide details how to configure FreeSWITCH dialplan rules, SIP profiles, URI parameters, CLI commands, and Event Socket Layer (ESL) event listeners.

---

## 2. Dialplan Configuration (`00_mrf.xml`)

To route inbound Mr interface calls from an S-CSCF or Application Server (AS) to `mod_mrf`, create a dialplan extension in FreeSWITCH.

### File Path: `conf/dialplan/default/00_mrf.xml`

```xml
<include>
  <!-- Route RFC 4240 Announcements and TS 24.147 Conferences to mod_mrf -->
  <extension name="3gpp_mrf_routing">
    <condition field="destination_number" expression="^(annc|dialog|conf.*)$">
      <!-- Execute mod_mrf application -->
      <action application="mrf_exec"/>
    </condition>
  </extension>
</include>
```

---

## 3. Sofia SIP Profile Configuration (`external.xml`)

To ensure standard IMS SIP headers are preserved and made available to `mod_mrf`, configure your Sofia SIP profile.

### File Path: `conf/sip_profiles/external.xml`

Ensure the following parameters are enabled:

```xml
<profile name="external">
  <settings>
    <!-- Retain incoming SIP headers for channel variable extraction -->
    <param name="enable-100rel" value="true"/>
    <param name="pass-callee-id" value="true"/>
    <param name="enable-compact-headers" value="false"/>
    
    <!-- Required for charging: without "verbatim" sofia keeps only the user part of
         P-Asserted-Identity ("alice" instead of "sip:alice@ims.example.org") -->
    <param name="p-asserted-id-parse" value="verbatim"/>

    <!-- Ensure SDP AMR/AMR-WB octet-align is enforced -->
    <param name="inbound-codec-negotiation" value="generous"/>
  </settings>
</profile>
```

### 3.1 Restrict who may send requests (ACL): required

> **mod_mrf must only be reachable by the IMS nodes that are allowed to use it.** Anything that can send an
> INVITE to the Mr profile can ask the MRF to play files or URLs and to open conferences, and those requests are
> charged to the identity in the INVITE. The MRF does not authenticate callers (`auth-calls` is normally `false` on a
> trusted Mr interface), so the **FreeSWITCH ACL is the access control**. Add one before putting the module in service.

1. Define a network list containing only your legitimate nodes (S-CSCF, IBCF, application servers) with
   `default="deny"`, and apply it to the Sofia profile that handles Mr calls:

   ```xml
   <!-- conf/autoload_configs/acl.conf.xml -->
   <configuration name="acl.conf" description="Network Lists">
     <network-lists>
       <list name="ims_core" default="deny">
         <node type="allow" cidr="10.20.0.10/32"/>   <!-- S-CSCF -->
         <node type="allow" cidr="10.20.0.20/32"/>   <!-- application server -->
       </list>
     </network-lists>
   </configuration>
   ```

   ```xml
   <!-- on the Sofia profile that receives Mr calls -->
   <param name="apply-inbound-acl" value="ims_core"/>
   ```

   Requests from any other address are refused with `403 Forbidden` and logged as
   `IP <addr> Rejected by acl "ims_core"`; they never reach the dialplan or `mrf_exec`.
2. Reload and check the list from `fs_cli` (`acl <ip> <list>` prints `true` or `false`):

   ```
   fs_cli> reloadacl
   fs_cli> acl 10.20.0.10 ims_core     # true  (S-CSCF)
   fs_cli> acl 192.0.2.99 ims_core     # false (anything else)
   ```
   then restart the profile (`sofia profile <name> restart`) so it picks up `apply-inbound-acl`.
3. Layer it: also restrict the SIP port at the network level (firewall / security group / IPsec or TLS between
   the nodes), and keep the Mr profile on its own interface or port. An ACL only checks the source IP, so it is not
   a substitute for network-level protection against spoofing. It does not cover RTP, which is limited by the
   SDP exchange and your firewall rules.
4. Keep the `mrf.conf` policy (`sound-root`, `play-schemes`, `conference-profiles`) as the second line of defence for
   what an allowed node may request.

---

## 4. Service Request URI Formats & Examples

`mod_mrf` parses Request-URIs received over the Mr interface to determine the requested media service.

### 4.1 RFC 4240 Announcement Service (`sip:annc@...`)

Plays audio prompts to the caller.

* **Format:** `sip:annc@<domain>;play=<relative_path>[;repeat=<count>]` (relative to `sound-root`, see 4.4)
* **`play=` forms:**
  * `en/us/welcome.wav` (no `scheme://`): a **relative** file, resolved to `<sound-root>/<play>`. Bare absolute paths
    (`/etc/x.wav`) are rejected. Path characters are letters, digits and `. _ + @ , ~ - /`; `.`, `..` and empty segments
    are rejected. A file that exists must also resolve (following symlinks) to a location inside `sound-root`.
  * `file:///var/lib/freeswitch/sounds/welcome.wav`: an **absolute** path, accepted only if it lies inside `sound-root`
    (same symlink check).
  * any other `scheme://value`, e.g. `tone_stream://%25(300,0,440)`, `local_stream://moh`, `http://host/x.wav`: passed
    to FreeSWITCH `playback` unchanged. `sound-root` does **not** apply to these. Restrict them with `play-schemes`
    (see 4.4); with that setting absent every scheme is allowed.
* **Encoding:** the value is percent-decoded once, so a literal `%` must be sent as `%25`
  (`tone_stream://%25(300,0,440)`); a bare `%(` is not a valid SIP URI and never reaches the module. Decoding happens
  before validation, so escaped forbidden characters are still rejected. `;` and `?` end the value.
* **Always rejected:** whitespace/control characters and `$ { } ` ' " \`, malformed escapes, `%00`, empty values.
  `repeat` is clamped to 1-10. A rejected request is answered `404` and is not charged.
* **Examples:**
  * Play file once:
    `sip:annc@mrf.operator.net;play=en/us/callie/ivy/8000/ivr-welcome.wav`
  * Play file 3 times:
    `sip:annc@mrf.operator.net;play=announcement.wav;repeat=3`

### 4.2 RFC 5552 VoiceXML & Interactive Dialog (`sip:dialog@...`)

Triggers interactive voice dialogs.

* **Format:** `sip:dialog@<domain>;play=<relative_path>` (same rules as 4.1)
* **Example:**
  `sip:dialog@mrf.operator.net;play=pin_prompt.wav`

### 4.3 3GPP TS 24.147 Multi-Party Conferencing (`sip:conf=...`)

Bridges callers into multi-party audio mix rooms.

* **Format:** `sip:conf=<room_id>@<domain>[;profile=<profile_name>]`
* **Constraints:** `room_id` and `profile_name` may contain only `A-Z a-z 0-9 _ -`. Anything else
  (for example `+pin+flags{...}`) is rejected with `404` and is not charged.
* **Examples:**
  * Standard conference room:
    `sip:conf=room101@mrf.operator.net`
  * HD Conference room with custom profile:
    `sip:conf=hd_boardroom@mrf.operator.net;profile=ultrahd`

### 4.4 Restricting what callers can request (`mrf.conf`)

Plain `play=` paths are relative to `sound-root`, which defaults to FreeSWITCH's sounds directory. By default any
existing conference profile and any `scheme://` value can be requested. To set the root explicitly and restrict
them, create `conf/autoload_configs/mrf.conf.xml` (read at module load; reload the module to apply changes):

```xml
<configuration name="mrf.conf" description="mod_mrf">
  <settings>
    <!-- plain and file:// play= paths must stay inside this directory (default: FreeSWITCH sounds dir) -->
    <param name="sound-root" value="/var/lib/freeswitch/sounds"/>
    <!-- comma-separated; profile= must be listed ("default" must be listed to allow the default profile) -->
    <!-- comma-separated schemes allowed in play= scheme:// values (not file://); unset = any scheme -->
    <param name="play-schemes" value="tone_stream,local_stream"/>
    <param name="conference-profiles" value="default,ultrahd"/>
    <!-- seconds between INTERIM charging events while a session is up; 0 disables (default 60) -->
    <param name="interim-interval" value="60"/>
  </settings>
</configuration>
```

A request outside the policy is answered `404` and is not charged. Leaving `conference-profiles` or `play-schemes` out leaves
them unrestricted; leaving `sound-root` out uses the default above.

---

## 5. Command-Line Interface (CLI) Reference

`mod_mrf` registers a native CLI command suite accessible via `fs_cli`.

### Usage
```bash
mrf [status|sessions|conf list]
```

### Command Reference

| Command | Description | Sample Output |
| :--- | :--- | :--- |
| `mrf status` | Displays module status and Release target | `+OK mod_mrf Release 19 (MRFC/MRFP Integrated) Active` |
| `mrf sessions` | Displays live MRF sessions, by service type | `Active MRF Sessions: 2 (IVR: 1, Conference: 1)` |
| `mrf conf list` | Displays live MRF conference sessions (callers, not rooms) | `Active MRF Conference Sessions: 1` |

---

## 6. TS 32.260 Telemetry & Event Socket Layer (ESL) Integration

`mod_mrf` emits custom charging events when sessions complete. External billing systems or Diameter agents (`mod_diameter`) can subscribe to these events via FreeSWITCH ESL.

### Subscribing to Charging Events in `fs_cli`
```bash
/events plain CUSTOM mrf::charging_event
```

### Sample Event Payload
```http
Event-Name: CUSTOM
Event-Subclass: mrf::charging_event
MRF-Session-ID: 7a8b9c0d-1234-5678-90ab-cdef12345678
P-Asserted-Identity: sip:alice@ims.mnc001.mcc001.3gppnetwork.org
P-Charging-Vector-ICID: icid-value=987654321@mrf.operator.net
P-Charging-Vector-Orig-IOI: operatorA.net
P-Charging-Vector-Term-IOI: operatorB.net
MRF-Service-Type: IVR
MRF-Resource-URI: sip:annc@mrf.operator.net;play=welcome.wav
MRF-Audio-Codec: AMR-WB
MRF-Start-Time: 1772370000000000
MRF-End-Time: 1772370015000000
MRF-Duration-Sec: 15
MRF-Result: OK
MRF-Event-Type: STOP
```

Events are emitted per session with the same ICID: `MRF-Event-Type: START` when the call is answered, `INTERIM` every
`interim-interval` seconds while it is up (`MRF-Duration-Sec` is the time so far), and `STOP` when it ends. A crash
mid-session still leaves START and the interims. `MRF-Result` is `FAILED` when the answer, playback (e.g. file not
found) or conference application did not succeed; billing should decide whether to charge those.
