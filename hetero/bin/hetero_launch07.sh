#!/bin/bash
# hetero_launch07.sh -- the 0.7 queue: gates first, then the launch.
#
# Why a 0.7 launcher at all: hetero_launch06.sh hard-codes the 0.6 slate
# (.summaries/0.6/PHASE_C*.md) and the 13,500 s item wall. 0.7's manifests are
# PHASE_D*.md, 26 items, TIMEOUTs 3,600-5,400, and the wall has to be re-derived for
# that leg mix (see the clock block). Every one of them needs gate slack, so the slate
# and the clock are both stated here. Read the dry-run BEFORE the launch: a
# `WILL RUN WITH NO GATE SLACK` line means the round will be funded, run, and killed
# mid-build for arithmetic (trap 26).
#
# Gate 0 re-measures every READ_BUDGET claim in the slate from the tree before the
# healthcheck runs. The probe BLOCKS a launch on an under-billed claim, and a claim goes
# stale the day an item lands and grows a file a later manifest quotes (trap 40) -- so the
# numbers are measured at launch, not transcribed by the planner and hoped for.
# hetero_phase.py's preflight() runs the same cure per item, which is the half that saves
# a queue MID-run, after item N lands and rots item N+1's manifest.
#
# Usage (from the repo root):
#   hetero/bin/hetero_launch07.sh --check          # gates + dry-run of the WHOLE slate, launches nothing
#   hetero/bin/hetero_launch07.sh --check A        # gates + dry-run of the first 9 items only
#   hetero/bin/hetero_launch07.sh --go A           # gates, then launch files 1-9  (D0a D0b D1a D1b D2a D2b D2c D3a D3b = ORDER 1-9)
#   hetero/bin/hetero_launch07.sh --go B           # gates, then launch files 10-17 (D3c D3d D4a D4b D5a D5b D5c D6a = ORDER 10,11,12,13,14,15,16,26)
#   hetero/bin/hetero_launch07.sh --go C           # gates, then launch files 17-26 (D6a D6b D6c D6d D6e D7a D7b D7c D8a D8b = ORDER 16..25; D6a folded in from B 2026-11-30, sorts FIRST)
#   hetero/bin/hetero_launch07.sh --go ALL         # one night, all 26 -- the cap CUTS it, see the note
# The slice is by FILENAME (the glob sorts D3c before D3d, and D4b sits between
# D4a and D5a), so the file ranges are NOT the ORDER ranges. The harness re-sorts
# every phase by ORDER internally (hetero_phase.py:500 `items.sort(key=order)`), so
# the RUN order inside a night is correct: D3d(10) before D3c(11), D4a(12) before
# D4b(26). D4b lands on night B, not night C, and D6b(17) lands on night C.
# Verified 2026-11-28: no phase-A item depends on a B/C item, and every intra-phase
# dependency is satisfied by the ORDER sort.
# D9a (full data reset) is NOT in this slate: the operator dropped it from 0.7 on
# 2026-11-28 and will reset by hand. Its authored manifest is parked at
# .summaries/0.7/PARKED_D9a.md -- the PARKED_ prefix keeps it out of the PHASE_D*.md
# glob, so the launcher cannot pick it up. The hand-reset recipe is in
# .summaries/0.7/PHASE_LEDGER.md.
# It works from any cwd: the script resolves the repo root from its own location.
# ---------------------------------------------------------------------------
# sh -> bash re-exec guard. MUST stay the first executable statement.
#
# WHY: /bin/sh on this box is dash, and `sh hetero_launch07.sh` dies at
# `set -uo pipefail` with "Illegal option -o pipefail". In dash that is NOT
# fatal -- it prints and keeps going, so a launcher ran half-understood.
# Everything below is bash-only: ${BASH_SOURCE[0]}, arrays, `[[`. Re-exec under
# bash BEFORE dash parses any of it; the test is POSIX and safe under `set -u`.
if [ -z "${BASH_VERSION:-}" ]; then
  if [ ! -f "$0" ]; then
    echo "hetero_launch07.sh: needs bash and cannot find its own file to re-exec (invoked through a pipe?). Run it as ./hetero_launch07.sh, or bash hetero_launch07.sh" >&2
    exit 2
  fi
  command -v bash >/dev/null 2>&1 || { echo "hetero_launch07.sh: needs bash, which is not on PATH" >&2; exit 2; }
  exec bash "$0" "$@"
fi

set -uo pipefail
# REPO ANCHOR: this script lives in hetero/bin, so `cd "$(dirname "$0")"` is not the
# repo root. Every path below is resolved from REPO, so the launcher works from any cwd.
SELF_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO="$(cd "$SELF_DIR/../.." && pwd)"
LIB="$REPO/hetero/lib"
export HETERO_LIB="$LIB"
cd "$REPO" || { echo "[launch07] HALT: cannot cd to repo root $REPO"; exit 1; }
export PATH="$HOME/.local/bin:$PATH"
set -a; source "$REPO/hetero/.hetero.env"; set +a

# THE CLOCK AND THE BUDGET, measured 2026-11-28 against this slate (25 dispatch rows,
# TIMEOUTs 3,600 / 4,200 / 5,400; sum of the legs = 108,600 s = 30.2 h; 2 passes = 60.3 h).
#
# The slack is a SAWTOOTH, not a slope: the funded legs re-consume the wall. The numbers
# below are the harness's OWN model -- `hetero_overnight.funding_warnings()` was run over
# this slate at every wall from 11,700 to 29,700 in 900 s steps, and re-run on 2026-11-28
# after the 9 new items landed. It reported ZERO-SLACK rows at 11,700 and 12,600 and CLEAN
#   12,600 -> ZERO slack on 15 of 25 rows (5 in phase A, 4 in B, 6 in C): the 3,600 and
#            the 5,400 legs cost the whole 11,700 s wall. Gate 4/4 HALTED the rehearsal on
#            2026-11-28. This is the 0.5 B4b value
#            wall). Gate 4/4 HALTED the rehearsal on 2026-11-28. This is the 0.5 B4b value
#            (trap 26: funded, not finishable) and it is NOT a safe default here.
#   13,500 -> ALL 25 rows slack-clean. Worst 2-pass per phase: A (9 items) 243,000 s =
#            67.5 h inside 72 h with 4.5 h spare; B (8) 216,000 s = 60.0 h; C (8) 60.0 h.

#   15,300 -> clean, but 9 x 2 = 76.5 h, so the 72 h cap cuts the late items off.
# The BUDGET alone does not buy retries -- the item clock must be chosen so the funded
# legs leave gate slack. Do NOT shorten a leg (a manifest TIMEOUT) to buy slack: a short
# leg is a worse round, not a cheaper one (trap 8). The retry pass runs a FRESH
# planner+coder context, which is the cure for a round that burned its context on a dead end.
ITEM_TIMEOUT="${ITEM_TIMEOUT:-13500}"     # 3.75 h/item: slack-clean for every 0.7 row
TOTAL_BUDGET="${TOTAL_BUDGET:-288000}"    # 80 h CAP, PER PHASE (raised 2026-12-01 from 72 h:
                                          # C is now 10 items with D6a folded in -- 10 x 2 x
                                          # 13,500 = 270,000 s = 75 h worst-case 2-pass, over
                                          # the old 72 h cap, which cut the last item's retry).
                                          # Measured 2026-11-28 with
                                          # `hetero_overnight.funding_warnings()` over the 26
                                          # rows: 12,600 is ZERO-slack on 15 of them (gate 5
                                          # HALTS -- trap 26); 13,500 is slack-clean on ALL 26.
                                          # Worst 2-pass per night at 13,500: A (9 items)
                                          # 243,000 s = 67.5 h, 4.5 h spare; B (8) 216,000 s =
                                          # 60.0 h; C (9 -- D4b joined 2026-11-28) 243,000 s =
                                          # 67.5 h. ALL 26 in one night is 702,000 s = 195 h,
                                          # which the cap CUTS MID-SLATE -- that is why 0.7 runs
                                          # as THREE nights. The 26 legs sum to 112,200 s =
                                          # 31.2 h; 2 passes = 62.3 h. Re-measure this line
                                          # before every launch: it rots the day an item lands.
MODE="${1:---check}"
PHASE="${2:-ALL}"

# ---------------------------------------------------------------------------
# THE SLATE. 26 items, ORDER 1..26. Phase A = files 1-9 (D0a D0b D1a D1b D2a D2b D2c
# D3a D3b = ORDER 1-9), phase B = files 10-17 (D3c D3d D4a D4b D5a D5b D5c D6a =
# ORDER 10,11,12,13,14,15,16,26), phase C = files 17-26 (D6a D6b D6c D6d D6e D7a D7b D7c
# D8a D8b = ORDER 16..25). D6a (index 16, ORDER 16) sits in BOTH the B and C slices: it was
# FOLDED into C on 2026-11-30 (it is the drill foundation D6b-D6e build on, and its B-night
# round never landed); ORDER 16 < D6b's 17, so the sort runs D6a FIRST in C. The slice is by
# FILENAME; the harness re-sorts by ORDER
# (hetero_phase.py:500), so the run order inside each night is 10,11,12,...,26.
# The split is a BUDGET split, not a
# dependency split: 9 items x 2 passes x 13,500 s = 67.5 h fits the 72 h cap,
# 26 items in one night do not (195 h) and the cap cuts the late ones off mid-night.
ALL_SLATE=()
for f in .summaries/0.7/PHASE_D*.md; do
  [ -e "$f" ] && ALL_SLATE+=("$f")
done
if [ ${#ALL_SLATE[@]} -eq 0 ]; then
  echo "[launch07] NO 0.7 manifests found (.summaries/0.7/PHASE_D*.md) -- refusing."
  exit 1
fi
case "$PHASE" in
  A)     SLATE=("${ALL_SLATE[@]:0:9}") ;;    # items 1-9   D0a..D3b
  B)     SLATE=("${ALL_SLATE[@]:9:8}") ;;   # items 10-17 D3d..D6b
  C)     SLATE=("${ALL_SLATE[@]:16}") ;;   # items 17-26 D6a..D8b (D6a folded in from B 2026-11-30: it is the drill foundation D6b-D6e build on, and ORDER 16 sorts it FIRST)
  ALL)   SLATE=("${ALL_SLATE[@]}") ;;
  *) echo "[launch07] HALT: phase must be A, B, C or ALL (got '$PHASE')"; exit 1 ;;
esac
if [ ${#SLATE[@]} -eq 0 ]; then
  echo "[launch07] HALT: phase '$PHASE' selected no manifests (slate has ${#ALL_SLATE[@]} files)"; exit 1
fi
MANIFESTS=()
for f in "${SLATE[@]}"; do MANIFESTS+=(--manifest "$f"); done
echo "[launch07] slate: phase $PHASE, ${#SLATE[@]} items: ${SLATE[*]}"

echo "[launch07] gate 0/6  the orchestrator brief resolves (THE 26-SECOND-ITEM KILLER)"
# Every coder leg is dispatched as `hetero_orch.py ... --brief handoff_prompt.md
# --handoff-dir <the manifest's own dir>`. If that file does not resolve, the
# orchestrator exits 2 BEFORE a leg starts, the queue sees "no source work to
# preserve", writes a report, spends the retry pass, and moves to the next item --
# so a whole slate burns in ~26 s per item and the night is over in ten minutes with
# ZERO code written and a pile of junk commits. Measured on 2026-11-28: 0.7 shipped
# with NO handoff_prompt.md (0.6's is a symlink to ../0.5/handoff_prompt.md, 0.5's is
# the real 28 KB brief), the rehearsal passed gates 0-4 green, and the launch died 15
# times in six minutes. The brief is the ONE input the gates did not check. Check it.
BRIEF_DIR=$(dirname "${SLATE[0]}")
if [ ! -e "$BRIEF_DIR/handoff_prompt.md" ]; then
  echo "[launch07] HALT: $BRIEF_DIR/handoff_prompt.md does not resolve."
  echo "           Every leg would exit 2 and the slate would burn at ~26 s/item."
  echo "           Fix: ln -s ../0.5/handoff_prompt.md $BRIEF_DIR/handoff_prompt.md"
  exit 1
fi
if [ ! -s "$(readlink -f "$BRIEF_DIR/handoff_prompt.md")" ]; then
  echo "[launch07] HALT: $BRIEF_DIR/handoff_prompt.md resolves but is EMPTY"; exit 1
fi
echo "           $(readlink -f "$BRIEF_DIR/handoff_prompt.md") ($(wc -c < "$(readlink -f "$BRIEF_DIR/handoff_prompt.md")") B)"

echo "[launch07] gate 1/6  re-measure every READ_BUDGET claim from the tree (trap 40)"
# The read-budget probe BLOCKS the launch on an under-billed claim, and a claim rots the
# day an item LANDS and grows a file a LATER manifest quotes. The numbers are bytes//4,
# so they are measured here, not transcribed by the planner and hoped for. Requote leaves
# an accurate manifest byte-identical, so this is a no-op on a healthy slate.
python3 "$LIB/hetero_requote.py" "${SLATE[@]}" > /tmp/launch07_requote.txt 2>&1
if [ $? -ne 0 ]; then echo "[launch07] HALT: READ_BUDGET claims could not be re-measured"; tail -20 /tmp/launch07_requote.txt; exit 1; fi
grep -q 're-measured from the tree' /tmp/launch07_requote.txt \
  && echo "           claims re-measured (see /tmp/launch07_requote.txt)" \
  || echo "           all claims already matched the tree"

echo "[launch07] gate 2/6  healthcheck"
python3 "$LIB/hetero_healthcheck.py" > /tmp/launch07_health.txt 2>&1
if [ $? -ne 0 ]; then echo "[launch07] HALT: healthcheck not ALL GREEN"; tail -20 /tmp/launch07_health.txt; exit 1; fi
echo "           ALL GREEN"

echo "[launch07] gate 3/6  the 0.5 AND 0.6 slates are still landed (a 0.7 round must not un-land them)"
# 0.7 builds ON TOP of 0.6 (the Lab, the dashboard, the replay clock, the drill branch),
# so both landed sets are the floor. A 0.7 item that breaks a 0.6 postcheck is a
# regression, and the only thing that catches it before the night is this gate.
python3 "$LIB/hetero_replay.py" --part-b --verify-rows --expect landed > /tmp/launch07_replay05.txt 2>&1
if [ $? -ne 0 ]; then echo "[launch07] HALT: a 0.5 verify row is red -- fix the state, never the gate"; tail -20 /tmp/launch07_replay05.txt; exit 1; fi
echo "           0.5 Part B rows green"
M06=()
for f in .summaries/0.6/PHASE_C*.md; do [ -e "$f" ] && M06+=(--manifest "$f"); done
python3 "$LIB/hetero_replay.py" "${M06[@]}" --verify-rows --expect landed > /tmp/launch07_replay06.txt 2>&1
if [ $? -ne 0 ]; then echo "[launch07] HALT: a 0.6 verify row is red -- fix the state, never the gate"; tail -20 /tmp/launch07_replay06.txt; exit 1; fi
echo "           0.6 verify rows green"

echo "[launch07] gate 4/6  rule-0 honesty control (the audit names the UNBUILT item)"
# Audit THE SLATE BEING LAUNCHED. The item is DERIVED from the audit, never hard-coded:
# a brief that names one rots the day it lands (trap 39).
UNBUILT=$(python3 - "${MANIFESTS[@]}" <<'PY'
import re, subprocess, sys, os
argv = sys.argv[1:]
if not argv:
    argv = ["--part-b"]
out = subprocess.run([sys.executable, os.environ["HETERO_LIB"] + "/hetero_replay.py",
                      *argv, "--audit"],
                     capture_output=True, text=True).stdout
ids = re.findall(r"^\s*([A-Z]\d*[a-z]?)\s+UNBUILT", out, re.M)
print(ids[0] if ids else "")
PY
)
if [ -n "$UNBUILT" ]; then
  python3 "$LIB/hetero_replay.py" "${MANIFESTS[@]}" --item "$UNBUILT" --expect unlanded > /tmp/launch07_ctl.txt 2>&1
  if [ $? -ne 0 ]; then echo "[launch07] HALT: $UNBUILT reads GREEN -- an unbuilt item whose checks pass is rule 0 broken"; tail -12 /tmp/launch07_ctl.txt; exit 1; fi
  echo "           $UNBUILT (derived from this slate, not hard-coded) reads red as it must"
else
  echo "           no UNBUILT item in the slate -- the control has nothing to control with"
fi


echo "[launch07] gate 5/6  funding slack (read this, do not skip it)"
# The dry-run MUST be run at the SAME clock as the launch. hetero_overnight's default
# --item-timeout is 12600, which is zero-slack for a 4,200 s leg (13,500 cost = the wall),
# so a dry-run at a DIFFERENT clock than the launch reports a slate that launches fine as
# one that halts -- a gate that cries wolf at the moment of launch is a gate an operator
# routes around. Pass the real number, the same one the launch uses.
python3 "$LIB/hetero_overnight.py" "${MANIFESTS[@]}" --cascade --retry-passes 1 \
    --item-timeout "$ITEM_TIMEOUT" --total-budget "$TOTAL_BUDGET" \
    --dry-run > /tmp/launch07_dry.txt 2>&1
grep -E 'WILL RUN WITH NO GATE SLACK|SLACK|WILL NOT RUN' /tmp/launch07_dry.txt || echo "           no slack warning"
grep -E '^  [A-Z]' /tmp/launch07_dry.txt | head -30
if grep -q 'WILL RUN WITH NO GATE SLACK' /tmp/launch07_dry.txt; then
  echo "[launch07] HALT: an item is funded with ZERO gate slack. Raise ITEM_TIMEOUT;"
  echo "           never shorten the leg -- a short leg is a worse round, not a cheaper one."
  exit 1
fi

if [ "$MODE" != "--go" ]; then
  echo "[launch07] --check: gates green, plan above, NOTHING LAUNCHED."
  exit 0
fi

echo "[launch07] LAUNCHING phase $PHASE under systemd-inhibit (this box suspends on idle AC)"
# A TIMESTAMPED log, and /tmp/overnight.out is repointed at it: hetero_overnight.py
# --status prints `tail -f /tmp/overnight.out` as its watch hint, and a fixed log name
# both loses the previous run and leaves that hint pointing at a finished slate.
LOG="/tmp/overnight_07_${PHASE}_$(date -u +%Y%m%d-%H%M%SZ).out"
ln -sf "$LOG" /tmp/overnight.out
# --cascade: a halt does not stop the queue. It preserves the round's work, cleans the
# tree, and runs the remaining items. Without it the queue STOPS at the first FAIL --
# which is what happened on the first 0.6 launch: C1a scored NO-MEASUREMENT in 25.9 s and
# the queue wrote "stopped -- not starting the next manifest (no --cascade)", leaving 10
# items and a 42 h budget idle. For an unattended 9-item phase that is the whole point of
# the flag. --retry-passes 1 re-dispatches a halted item once with a FRESH planner+coder
# context, which is the cure for a round that burned its own context on a dead end.
setsid nohup systemd-inhibit --what=idle:sleep --who=hetero-overnight \
    --why="phase 0.7 rounds" \
  python3 "$LIB/hetero_overnight.py" "${MANIFESTS[@]}" \
    --cascade --retry-passes 1 \
    --xvfb --item-timeout "$ITEM_TIMEOUT" --total-budget "$TOTAL_BUDGET" --yes \
  > "$LOG" 2>&1 < /dev/null &
disown
sleep 3
echo "[launch07] launched phase $PHASE. Log: $LOG  (also /tmp/overnight.out)"
echo "[launch07] watch:  tail -f $LOG"
echo "[launch07]        python3 $LIB/hetero_overnight.py --status"
echo "[launch07] stop:  $REPO/hetero/bin/hetero_stop.sh"

