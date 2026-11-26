#!/bin/bash
# hetero_launch06.sh -- the 0.6 queue: gates first, then the launch.
#
# Why a 0.6 launcher at all: hetero_launch.sh hard-codes the 0.5 slate and
# --item-timeout 12600, which is B4b's ZERO-SLACK value (trap 26). 0.6's manifests are
# PHASE_C*.md, and every one of them needs gate slack, so the slate and the clock are
# both stated here. Read the dry-run BEFORE the launch: a `WILL RUN WITH NO GATE SLACK`
# line means the round will be funded, run, and killed mid-build for arithmetic.
#
# Gate 0 re-measures every READ_BUDGET claim in the slate from the tree before the
# healthcheck runs. The probe BLOCKS a launch on an under-billed claim, and a claim goes
# stale the day an item lands and grows a file a later manifest quotes (trap 40) -- so the
# numbers are measured at launch, not transcribed by the planner and hoped for. Measured
# 2026-11-24: run by hand at 17:40Z, re-rotted by 22:06Z, C2b + C2c PREFLIGHT-halted with
# NO leg ever run. hetero_phase.py's preflight() runs the same cure per item, which is the
# half that saves a queue MID-run, after item N lands and rots item N+1's manifest.
#
# Usage (from the repo root):
#         hetero/bin/hetero_launch06.sh --check   # gates + dry-run plan only, launches nothing
#         hetero/bin/hetero_launch06.sh --go      # gates, then launch under systemd-inhibit
# It works from any cwd: the script resolves the repo root from its own location.
# ---------------------------------------------------------------------------
# sh -> bash re-exec guard. MUST stay the first executable statement.
#
# WHY: /bin/sh on this box is dash, and `sh hetero_launch06.sh` dies at
# `set -uo pipefail` with "Illegal option -o pipefail". In dash that is NOT
# fatal -- it prints and keeps going, so a launcher ran half-understood.
# Everything below is bash-only: ${BASH_SOURCE[0]}, arrays, `[[`. Re-exec under
# bash BEFORE dash parses any of it; the test is POSIX and safe under `set -u`.
# The guards cover `sh < script` (empty $0) and a box with no bash: both exit
# non-zero with a reason instead of exec'ing a nothing.
if [ -z "${BASH_VERSION:-}" ]; then
  if [ ! -f "$0" ]; then
    echo "hetero_launch06.sh: needs bash and cannot find its own file to re-exec (invoked through a pipe?). Run it as ./hetero_launch06.sh, or bash hetero_launch06.sh" >&2
    exit 2
  fi
  command -v bash >/dev/null 2>&1 || { echo "hetero_launch06.sh: needs bash, which is not on PATH" >&2; exit 2; }
  exec bash "$0" "$@"
fi

set -uo pipefail
# REPO ANCHOR. The harness moved into hetero/{bin,lib} on 2026-11-26, and this script lives in
# hetero/bin -- so `cd "$(dirname "$0")"` (the original line) now lands in hetero/bin, which is
# not a git root, has no .summaries, and no CMakeLists. Every path below is resolved from REPO,
# so the launcher works from any cwd. LIB is exported for the python heredocs, whose quoted
# delimiters deliberately do not expand shell variables.
SELF_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO="$(cd "$SELF_DIR/../.." && pwd)"
LIB="$REPO/hetero/lib"
export HETERO_LIB="$LIB"
cd "$REPO" || { echo "[launch06] HALT: cannot cd to repo root $REPO"; exit 1; }
export PATH="$HOME/.local/bin:$PATH"
set -a; source "$REPO/hetero/.hetero.env"; set +a

# MEASURED, not guessed. The largest TIMEOUT in the 0.6 slate is 5,400 (C1d, C4b), and a
# THE CLOCK AND THE BUDGET, measured 2026-11-23 against this slate (9 dispatch rows,
# TIMEOUTs 3,000-5,400; the 2 verify rows cost ~0.1 s).
#
# The slack is a SAWTOOTH, not a slope. rounds_fundable(wall,leg) = (wall-900-leg)//leg and
# cost = (1+rounds)*leg + 900, so RAISING the item wall funds MORE coder legs, which
# re-consumes the wall and collapses the slack again. Three measured points:
#   19,800 -> every row slack-clean, BUT worst case 9 items x 2 passes = 356,400 s = 99 h,
#            so a 72 h budget CUTS OFF the late items -- the opposite of "everyone retries".
#   14,400 -> the 4,200 s rows fund 2 legs, cost 13,500 = the whole 13,500 s wall, SLACK 0.
#            Trap 26 exactly (funded, not finishable); gate 4/4 halts on it. Verified.
#   13,500 -> ALL 9 rows fund >=1 round with slack >=900 s, and 9 x 2 passes = 243,000 s
#            = 67.5 h, inside 72 h with 4.5 h to spare. This is the value that buys what the
#            operator asked for: every item gets its retry, inside the cap. Verified by dry-run.
# The BUDGET alone does not buy retries -- the item clock must be chosen so the funded legs
# leave gate slack. Do NOT shorten a leg (a manifest TIMEOUT) to buy slack: a short leg is a
# worse round, not a cheaper one (trap 8). The retry pass runs a FRESH planner+coder context,
# which is the cure for a round that burned its context on a dead end -- that is the 2nd chance.
ITEM_TIMEOUT="${ITEM_TIMEOUT:-13500}"     # 3.75 h/item: slack-clean for every 0.6 row
TOTAL_BUDGET="${TOTAL_BUDGET:-259200}"    # 72 h CAP. Measured 2026-11-24 after C3a landed:
                                          # 8 DISPATCH rows (C1c C1d C2a C2b C2c C3b C4a C4b)
                                          # + 3 verify rows (C1a C1b C3a, ~0 s each), 0 STATUS
                                          # keys. Worst case 8 x 2 passes x 13,500 s = 216,000 s
                                          # = 60 h, so 12 h spare under the cap. Sum of the
                                          # dispatch rows' TIMEOUTs is 48,600 s = 13.5 h of leg
                                          # time; 2 passes = 27 h. Re-measure this line before
                                          # every launch -- it rots the day an item lands.
MODE="${1:---check}"

MANIFESTS=()
SLATE=()
for f in .summaries/0.6/PHASE_C*.md; do
  [ -e "$f" ] && MANIFESTS+=(--manifest "$f") && SLATE+=("$f")
done
if [ ${#MANIFESTS[@]} -eq 0 ]; then
  echo "[launch06] NO 0.6 manifests found (.summaries/0.6/PHASE_C*.md) -- refusing."
  exit 1
fi
echo "[launch06] slate: ${MANIFESTS[*]}"

echo "[launch06] gate 0/5  re-measure every READ_BUDGET claim from the tree (trap 40)"
# The read-budget probe BLOCKS the launch on an under-billed claim, and a claim rots the
# day an item LANDS and grows a file a LATER manifest quotes. The numbers are bytes//4,
# so they are measured here, not transcribed by the planner and hoped for. Measured
# 2026-11-24: this cure was run BY HAND at 17:40Z, the slate re-rotted as items landed,
# and by 22:06Z C2b and C2c were dying at PREFLIGHT in ~0.7 s each with NO leg ever run.
# A cure the operator must remember is a cure that fires once a night, not one a launch
# runs every time. Requote leaves an accurate manifest byte-identical, so this is a no-op
# on a healthy slate.
python3 "$LIB/hetero_requote.py" "${SLATE[@]}" > /tmp/launch06_requote.txt 2>&1
if [ $? -ne 0 ]; then echo "[launch06] HALT: READ_BUDGET claims could not be re-measured"; tail -20 /tmp/launch06_requote.txt; exit 1; fi
grep -q 're-measured from the tree' /tmp/launch06_requote.txt \
  && echo "           claims re-measured (see /tmp/launch06_requote.txt)" \
  || echo "           all claims already matched the tree"

echo "[launch06] gate 1/5  healthcheck"
python3 "$LIB/hetero_healthcheck.py" > /tmp/launch06_health.txt 2>&1
if [ $? -ne 0 ]; then echo "[launch06] HALT: healthcheck not ALL GREEN"; tail -20 /tmp/launch06_health.txt; exit 1; fi
echo "           ALL GREEN"

echo "[launch06] gate 2/5  the 0.5 slate is still landed (a 0.6 round must not un-land it)"
python3 "$LIB/hetero_replay.py" --part-b --verify-rows --expect landed > /tmp/launch06_replay.txt 2>&1
if [ $? -ne 0 ]; then echo "[launch06] HALT: a 0.5 verify row is red -- fix the state, never the gate"; tail -20 /tmp/launch06_replay.txt; exit 1; fi
echo "           all verify rows green"

echo "[launch06] gate 3/5  rule-0 honesty control (the audit names the UNBUILT item)"
# Audit THE SLATE BEING LAUNCHED, not --part-b. On a 0.6 launch the unbuilt work is
# C1b..C4b; every 0.5 row is landed, so auditing 0.5 here printed "no UNBUILT item"
# and the control ran vacuously -- a rule-0 gate that checks nothing is exactly the
# defect trap 39 names. The item is DERIVED from the audit, never hard-coded: a brief
# that names one rots the day it lands.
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
  python3 "$LIB/hetero_replay.py" "${MANIFESTS[@]}" --item "$UNBUILT" --expect unlanded > /tmp/launch06_ctl.txt 2>&1
  if [ $? -ne 0 ]; then echo "[launch06] HALT: $UNBUILT reads GREEN -- an unbuilt item whose checks pass is rule 0 broken"; tail -12 /tmp/launch06_ctl.txt; exit 1; fi
  echo "           $UNBUILT (derived from this slate, not hard-coded) reads red as it must"
else
  echo "           no UNBUILT item in the slate -- the control has nothing to control with"
fi

echo "[launch06] gate 4/5  funding slack (read this, do not skip it)"
# The dry-run MUST be run at the SAME clock as the launch. hetero_overnight's default
# --item-timeout is 12600, which is zero-slack for a TIMEOUT 3,600/5,400 item (trap 26), so a
# dry-run at the default reports "WILL RUN WITH NO GATE SLACK" for a slate that launches fine
# at 16200 -- a gate that cries wolf at the moment of launch is a gate an operator routes
# around. Pass the real number.
python3 "$LIB/hetero_overnight.py" "${MANIFESTS[@]}" --cascade --retry-passes 1 \
    --item-timeout "$ITEM_TIMEOUT" --total-budget "$TOTAL_BUDGET" \
    --dry-run > /tmp/launch06_dry.txt 2>&1
grep -E 'WILL RUN WITH NO GATE SLACK|SLACK|WILL NOT RUN' /tmp/launch06_dry.txt || echo "           no slack warning"
grep -E '^  [A-Z]' /tmp/launch06_dry.txt | head -30
if grep -q 'WILL RUN WITH NO GATE SLACK' /tmp/launch06_dry.txt; then
  echo "[launch06] HALT: an item is funded with ZERO gate slack. Raise --item-timeout;"
  echo "           never shorten the leg -- a short leg is a worse round, not a cheaper one."
  exit 1
fi

if [ "$MODE" != "--go" ]; then
  echo "[launch06] --check: gates green, plan above, NOTHING LAUNCHED."
  exit 0
fi

echo "[launch06] LAUNCHING under systemd-inhibit (this box suspends on idle AC)"
# A TIMESTAMPED log, and /tmp/overnight.out is repointed at it: hetero_overnight.py
# --status prints `tail -f /tmp/overnight.out` as its watch hint, and a fixed log name
# both loses the previous run and leaves that hint pointing at a finished slate.
LOG="/tmp/overnight_06_$(date -u +%Y%m%d-%H%M%SZ).out"
ln -sf "$LOG" /tmp/overnight.out
# --cascade: a halt does not stop the queue. It preserves the round's work, cleans the
# tree, and runs the remaining items. Without it the queue STOPS at the first FAIL -- which
# is what happened on the first 0.6 launch: C1a scored NO-MEASUREMENT in 25.9 s and the
# queue wrote "stopped -- not starting the next manifest (no --cascade)", leaving 10 items
# and a 42 h budget idle. For an unattended 11-item slate that is the whole point of the
# flag. --retry-passes 1 re-dispatches a halted item once with a FRESH planner+coder
# context, which is the cure for a round that burned its own context on a dead end.
setsid nohup systemd-inhibit --what=idle:sleep --who=hetero-overnight \
    --why="phase 0.6 rounds" \
  python3 "$LIB/hetero_overnight.py" "${MANIFESTS[@]}" \
    --cascade --retry-passes 1 \
    --xvfb --item-timeout "$ITEM_TIMEOUT" --total-budget "$TOTAL_BUDGET" --yes \
  > "$LOG" 2>&1 < /dev/null &
disown
sleep 3
echo "[launch06] launched. Log: $LOG  (also /tmp/overnight.out)"
echo "[launch06] watch:  tail -f $LOG"
echo "[launch06]        python3 $LIB/hetero_overnight.py --status"
echo "[launch06] stop:  $REPO/hetero/bin/hetero_stop.sh"
