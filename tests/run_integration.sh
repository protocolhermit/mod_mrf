#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
#
# mod_mrf - IMS Media Resource Function (MRFC/MRFP) module for FreeSWITCH
# Copyright (C) 2026 Protocol Hermit <protocolhermit@gmail.com>
#
# This program is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation, either version 3 of the License, or
# (at your option) any later version.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with this program.  If not, see <https://www.gnu.org/licenses/>.

# mod_mrf integration: boots a private FreeSWITCH (sip :5095, ESL :8031) with the freshly built
# mod_mrf.so and drives it with sipp. Usage: tests/run_integration.sh   (run `make` first)
set -u
DIR="$(cd "$(dirname "$0")" && pwd)"
SO="$DIR/../.libs/mod_mrf.so"
FSDIR=/usr/local/freeswitch
BASE=/tmp/mrf_fs
LOG=$BASE/log/freeswitch.log
FS_CLI="$FSDIR/bin/fs_cli -P 8031"
PASS=0; FAIL=0

[ -f "$SO" ] || { echo "build mod_mrf first (make)"; exit 2; }
pkill -9 -f "sipp -sf $DIR/sipp" 2>/dev/null; pkill -9 -f "freeswitch -nc.*$BASE" 2>/dev/null; sleep 1
trap 'pkill -9 -f "sipp -sf $DIR/sipp" 2>/dev/null' EXIT
rm -rf $BASE; mkdir -p $BASE/log $BASE/db $BASE/run $BASE/mod
# private module dir so the system-installed mod_mrf.so is never touched
for m in console logfile event_socket commands dptools dialplan_xml sofia sndfile conference tone_stream; do
  ln -s $FSDIR/mod/mod_$m.so $BASE/mod/mod_$m.so
done
ln -s "$(readlink -f "$SO")" $BASE/mod/mod_mrf.so
# 1s of 8kHz silence
python3 -c "import wave;w=wave.open('$BASE/ok.wav','wb');w.setnchannels(1);w.setsampwidth(2);w.setframerate(8000);w.writeframes(b'\0\0'*8000);w.close()"

$FSDIR/bin/freeswitch -nc -nonat -conf "$DIR/fs_sandbox" -log $BASE/log -db $BASE/db -run $BASE/run -mod $BASE/mod >$BASE/stdout 2>&1 &
for i in $(seq 30); do $FS_CLI -x "mrf status" 2>/dev/null | grep -q "mod_mrf" && break; sleep 1; done
$FS_CLI -x "mrf status" 2>/dev/null | grep -q "mod_mrf" || { echo "FAIL: FreeSWITCH/mod_mrf did not start"; tail -20 $BASE/stdout; exit 1; }

# run <name> <scenario> <uri> <must-match-regex> [must-NOT-match-regex]
run() {
  local name=$1 scen=$2 uri=$3 want=$4 deny=${5:-} start; start=$(wc -l <$LOG)
  if timeout 25 sipp -sf "$DIR/sipp/$scen.xml" -key uri "$uri" -p 5096 -m 1 -nd -i 127.0.0.1 127.0.0.1:${PORT:-5095} >$BASE/sipp_$name.out 2>&1; then ok=1; else ok=0; fi
  sleep 1
  local seg; seg=$(tail -n +$((start+1)) $LOG)
  if [ $ok = 1 ] && grep -qE "$want" <<<"$seg" && { [ -z "$deny" ] || ! grep -qE "$deny" <<<"$seg"; }; then
    PASS=$((PASS+1)); echo "PASS: $name"
  else
    FAIL=$((FAIL+1)); echo "FAIL: $name (sipp_ok=$ok want=/$want/ deny=/$deny/)"; grep "mod_mrf" <<<"$seg" | head -5
  fi
}
EVENTS=$BASE/events.jsonl
python3 "$DIR/esl_capture.py" 8031 $EVENTS & CAP=$!
trap 'kill $CAP 2>/dev/null; pkill -9 -f "sipp -sf $DIR/sipp" 2>/dev/null' EXIT
sleep 1
# ev <name> <python-bool-expr over last event e> : asserts on the most recent charging event
ev() {
  if python3 - "$EVENTS" "$2" <<'PY'
import json,sys
evs=[json.loads(l) for l in open(sys.argv[1]) if l.strip()]
e=lambda k:(evs[-1].get(k) or [""])[0] if evs else ""
types=[x.get("MRF-Event-Type",[""])[0] for x in evs]
j=len(types)-2
while j>=0 and types[j]!="STOP": j-=1
blk=types[j+1:]     # START, INTERIM..., STOP of the latest session
sys.exit(0 if evs and eval(sys.argv[2]) else 1)
PY
  then PASS=$((PASS+1)); echo "PASS: $1"; else FAIL=$((FAIL+1)); echo "FAIL: $1"; tail -1 $EVENTS; fi
}
PLAY=ok.wav; PLAYFULL=$BASE/ok.wav     # play= is relative to sound-root (=$BASE in the sandbox)
run annc_ok         uac_annc   "sip:annc@mrf.test;play=$PLAY;repeat=2"       "Dispatching IVR playback file=$PLAYFULL repeat=2"
ev annc_ok_charging 'e("MRF-Service-Type")=="IVR" and e("MRF-Event-Type")=="STOP" and e("MRF-Result")=="OK" and blk[0]=="START" and blk[-1]=="STOP" and e("P-Asserted-Identity")=="sip:alice@ims.test" and e("Event-Name")=="CUSTOM" and len(evs[-1]["Event-Name"])==1 and e("P-Charging-Vector-ICID")=="mrftest123@ims.test" and e("P-Charging-Vector-Orig-IOI")=="operatorA.net" and e("MRF-Resource-URI").startswith("sip:annc@mrf.test;play=") and e("MRF-Audio-Codec")=="PCMU" and 1<=int(e("MRF-Duration-Sec"))<=3'
run annc_repeat_cap uac_annc   "sip:annc@mrf.test;play=$PLAY;repeat=2000000000" "Dispatching IVR playback file=$PLAYFULL repeat=10"
ev annc_cap_charging 'int(e("MRF-Duration-Sec"))>=9 and int(e("MRF-Duration-Sec"))<=12 and blk.count("INTERIM")>=5 and blk.count("INTERIM")<=11'
# schemes pass through (tone_stream is in play-schemes); http is not, so it is refused without any network access
run annc_tone       uac_annc   "sip:annc@mrf.test;play=tone_stream://%25(300,0,440)" "Dispatching IVR playback file=tone_stream://%\\(300,0,440\\)"
ev annc_tone_charging 'e("MRF-Service-Type")=="IVR" and e("MRF-Result")=="OK" and blk[-1]=="STOP"'
N3=$(wc -l <$EVENTS)
run annc_scheme_denied uac_reject "sip:annc@mrf.test;play=http://evil.test/x.wav" "scheme http not allowed" "Dispatching IVR"
[ "$(wc -l <$EVENTS)" = "$N3" ] && { PASS=$((PASS+1)); echo "PASS: scheme_denied_no_charging"; } || { FAIL=$((FAIL+1)); echo "FAIL: scheme_denied_no_charging"; }
# file://<absolute> is accepted only inside sound-root
run annc_file_abs   uac_annc   "sip:annc@mrf.test;play=file://$PLAYFULL"      "Dispatching IVR playback file=$PLAYFULL repeat=1"
# ACL: the "ims_core" list (applied to the mr profile) lets 127.0.0.1 through; the "nobody" list refuses everything
NA=$(wc -l <$EVENTS)
PORT=5097 run acl_denied uac_forbidden "sip:annc@mrf.test;play=ok.wav" "Rejected by acl" "Dispatching IVR"
[ "$(wc -l <$EVENTS)" = "$NA" ] && { PASS=$((PASS+1)); echo "PASS: acl_denied_no_charging"; } || { FAIL=$((FAIL+1)); echo "FAIL: acl_denied_no_charging"; }
N0=$(wc -l <$EVENTS)
run annc_file_abs_outside uac_reject "sip:annc@mrf.test;play=file:///etc/hostname" "not allowed" "Dispatching IVR"
run annc_traversal  uac_reject "sip:annc@mrf.test;play=../etc/passwd"   "Unrecognized MRF Request-URI" "Dispatching IVR"
# rejected URIs must not produce a charging record
[ "$(wc -l <$EVENTS)" = "$N0" ] && { PASS=$((PASS+1)); echo "PASS: reject_no_charging_annc"; } || { FAIL=$((FAIL+1)); echo "FAIL: reject_no_charging_annc"; }
run conf_ok         uac_conf   "sip:conf=room1@mrf.test;profile=default"     "conference\(room1\)"
ev conf_ok_charging 'e("MRF-Service-Type")=="CONFERENCE" and blk[0]=="START" and "INTERIM" in blk and blk[-1]=="STOP" and e("P-Charging-Vector-ICID")=="mrftest123@ims.test"'
# a missing sound file is reported FAILED (not silently billed as OK)
run annc_missing    uac_annc   "sip:annc@mrf.test;play=nofile.wav"     "Dispatching IVR playback file=$BASE/nofile.wav"
ev annc_missing_charging 'e("MRF-Event-Type")=="STOP" and e("MRF-Result")=="FAILED"'
# policy: file outside sound-root / profile not in allowlist are rejected and not charged
N2=$(wc -l <$EVENTS)
run annc_absolute   uac_reject "sip:annc@mrf.test;play=$PLAYFULL"             "Unrecognized MRF Request-URI" "Dispatching IVR"
# a symlink inside sound-root that points outside it must not be playable
ln -sf /etc/hostname $BASE/escape.wav
run annc_symlink_escape uac_reject "sip:annc@mrf.test;play=escape.wav"       "not allowed" "Dispatching IVR"
run conf_bad_profile  uac_reject "sip:conf=room1@mrf.test;profile=ultrahd"   "not allowed" "conference\\("
[ "$(wc -l <$EVENTS)" = "$N2" ] && { PASS=$((PASS+1)); echo "PASS: policy_no_charging"; } || { FAIL=$((FAIL+1)); echo "FAIL: policy_no_charging"; }
# an announcement URI carrying conf= must not become a conference
run annc_stray_conf   uac_reject "sip:annc@mrf.test;conf=r1"                 "Unrecognized MRF Request-URI" "conference\\("
N1=$(($(wc -l <$EVENTS)))
run conf_inject     uac_reject "sip:conf=room1+1234+flags{moderator}@mrf.test" "Unrecognized MRF Request-URI" "Dispatching IVR|conference\("

[ "$(wc -l <$EVENTS)" = "$N1" ] && { PASS=$((PASS+1)); echo "PASS: reject_no_charging_conf"; } || { FAIL=$((FAIL+1)); echo "FAIL: reject_no_charging_conf"; }
# mrf CLI must reflect live sessions (not hardcoded zeros)
api_check() { local name=$1 got=$2 want=$3
  if grep -qE "$want" <<<"$got"; then PASS=$((PASS+1)); echo "PASS: $name"; else FAIL=$((FAIL+1)); echo "FAIL: $name (got: $got)"; fi; }
api_check api_idle "$($FS_CLI -x 'mrf sessions')" "Active MRF Sessions: 0"
timeout 25 sipp -sf "$DIR/sipp/uac_conf.xml" -key uri "sip:conf=apiroom@mrf.test" -p 5096 -m 1 -nd -i 127.0.0.1 127.0.0.1:5095 >$BASE/sipp_api.out 2>&1 & APIP=$!
sleep 1
api_check api_sessions_live "$($FS_CLI -x 'mrf sessions')" "Active MRF Sessions: 1 .*Conference: 1"
api_check api_conf_live     "$($FS_CLI -x 'mrf conf list')" "Active MRF Conference Sessions: 1"
api_check api_start_event_live "$(grep -c '"MRF-Event-Type": \["START"\]' $EVENTS)" "^[1-9]"
api_check acl_list_allows   "$($FS_CLI -x 'acl 127.0.0.1 ims_core')" "^true"
api_check acl_list_denies   "$($FS_CLI -x 'acl 10.9.9.9 ims_core')" "^false"
api_check acl_nobody_denies "$($FS_CLI -x 'acl 127.0.0.1 nobody')" "^false"
api_check api_status        "$($FS_CLI -x 'mrf status')" "^\+OK mod_mrf"
api_check api_unknown       "$($FS_CLI -x 'mrf bogus')" "^-ERR"
wait $APIP; sleep 1
api_check api_after_hangup  "$($FS_CLI -x 'mrf sessions')" "Active MRF Sessions: 0"
[ -n "${KEEP:-}" ] || $FS_CLI -x "fsctl shutdown now" >/dev/null 2>&1
echo "== $PASS passed, $FAIL failed (logs: $BASE) =="
# FreeSWITCH logs/db embed the machine hostname: keep them only when something failed (or KEEP=1)
if [ $FAIL = 0 ]; then sleep 2; [ -n "${KEEP:-}" ] || rm -rf $BASE; fi
[ $FAIL = 0 ]
