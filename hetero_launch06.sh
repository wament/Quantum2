#!/bin/bash
# hetero_launch06.sh -- the 0.6 queue: gates first, then the launch.
#
# Why a 0.6 launcher at all: hetero_launch.sh hard-codes the 0.5 slate and
# --item-timeout 12600, which is B4b's ZERO-SLACK value (trap 26). 0.6's manifests are
# PHASE_C*.md, and every one of them needs gate slack, so the slate and the clock are
# both stated here. Read the dry-run BEFORE the launch: a `WILL RUN WITH NO GATE SLACK`
# line means the round will be funded, run, and killed mid-build for arithmetic.
#
# Usage:  ./hetero_launch06.sh --check      # gates + dry-run plan only, launches nothing
#         ./hetero_launch06.sh --go         # gates, then launch under systemd-inhibit
set -uo pipefail
cd "$(dirname "$0")"
export PATH="$HOME/.local/bin:$PATH"
set -a; source .hetero.env; set +a

# MEASURED, not guessed. The largest TIMEOUT in the 0.6 slate is 5,400 (C1d, C4b), and a
# 3-round ceiling costs 3*TIMEOUT + 900; at the 0.5 launcher's 12,600 every 0.6 item is
# zero-slack, at 16,200 four are, at 18,000 two are. The queue's own funding_warnings says
# "raise --item-timeout to at least 18,900s" for a TIMEOUT 5,400 item; 19,800 clears that
# with 900 s to spare, and the dry-run at 19,800 prints NO slack warning at all. The driver
# self-limits the big items to 2 of the 3 rounds, so it stops itself before the queue's kill.
# Do NOT shorten a leg to buy slack: a short leg is a worse round, not a cheaper one (trap 8).
ITEM_TIMEOUT="${ITEM_TIMEOUT:-19800}"     # 5.5 h per item, gate slack included
TOTAL_BUDGET="${TOTAL_BUDGET:-151200}"    # 42 h: 11 items; a dispatch gate, not a clock (trap 7)
MODE="${1:---check}"

MANIFESTS=()
for f in .summaries/0.6/PHASE_C*.md; do
  [ -e "$f" ] && MANIFESTS+=(--manifest "$f")
done
if [ ${#MANIFESTS[@]} -eq 0 ]; then
  echo "[launch06] NO 0.6 manifests found (.summaries/0.6/PHASE_C*.md) -- refusing."
  exit 1
fi
echo "[launch06] slate: ${MANIFESTS[*]}"

echo "[launch06] gate 1/4  healthcheck"
./hetero_healthcheck.py > /tmp/launch06_health.txt 2>&1
if [ $? -ne 0 ]; then echo "[launch06] HALT: healthcheck not ALL GREEN"; tail -20 /tmp/launch06_health.txt; exit 1; fi
echo "           ALL GREEN"

echo "[launch06] gate 2/4  the 0.5 slate is still landed (a 0.6 round must not un-land it)"
python3 hetero_replay.py --part-b --verify-rows --expect landed > /tmp/launch06_replay.txt 2>&1
if [ $? -ne 0 ]; then echo "[launch06] HALT: a 0.5 verify row is red -- fix the state, never the gate"; tail -20 /tmp/launch06_replay.txt; exit 1; fi
echo "           all verify rows green"

echo "[launch06] gate 3/4  rule-0 honesty control (the audit names the UNBUILT item)"
# Audit THE SLATE BEING LAUNCHED, not --part-b. On a 0.6 launch the unbuilt work is
# C1b..C4b; every 0.5 row is landed, so auditing 0.5 here printed "no UNBUILT item"
# and the control ran vacuously -- a rule-0 gate that checks nothing is exactly the
# defect trap 39 names. The item is DERIVED from the audit, never hard-coded: a brief
# that names one rots the day it lands.
UNBUILT=$(python3 - "${MANIFESTS[@]}" <<'PY'
import re, subprocess, sys
argv = sys.argv[1:]
if not argv:
    argv = ["--part-b"]
out = subprocess.run([sys.executable, "hetero_replay.py", *argv, "--audit"],
                     capture_output=True, text=True).stdout
ids = re.findall(r"^\s*([A-Z]\d*[a-z]?)\s+UNBUILT", out, re.M)
print(ids[0] if ids else "")
PY
)
if [ -n "$UNBUILT" ]; then
  python3 hetero_replay.py "${MANIFESTS[@]}" --item "$UNBUILT" --expect unlanded > /tmp/launch06_ctl.txt 2>&1
  if [ $? -ne 0 ]; then echo "[launch06] HALT: $UNBUILT reads GREEN -- an unbuilt item whose checks pass is rule 0 broken"; tail -12 /tmp/launch06_ctl.txt; exit 1; fi
  echo "           $UNBUILT (derived from this slate, not hard-coded) reads red as it must"
else
  echo "           no UNBUILT item in the slate -- the control has nothing to control with"
fi

echo "[launch06] gate 4/4  funding slack (read this, do not skip it)"
# The dry-run MUST be run at the SAME clock as the launch. hetero_overnight's default
# --item-timeout is 12600, which is zero-slack for a TIMEOUT 3,600/5,400 item (trap 26), so a
# dry-run at the default reports "WILL RUN WITH NO GATE SLACK" for a slate that launches fine
# at 16200 -- a gate that cries wolf at the moment of launch is a gate an operator routes
# around. Pass the real number.
python3 hetero_overnight.py "${MANIFESTS[@]}" --cascade --retry-passes 1 \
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
  python3 hetero_overnight.py "${MANIFESTS[@]}" \
    --cascade --retry-passes 1 \
    --xvfb --item-timeout "$ITEM_TIMEOUT" --total-budget "$TOTAL_BUDGET" --yes \
  > "$LOG" 2>&1 < /dev/null &
disown
sleep 3
echo "[launch06] launched. Log: $LOG  (also /tmp/overnight.out)"
echo "[launch06] watch:  tail -f /tmp/overnight_06.out"
echo "[launch06]        python3 hetero_overnight.py --status"
echo "[launch06] stop:  ./hetero_stop.sh"
