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

ITEM_TIMEOUT="${ITEM_TIMEOUT:-16200}"     # funds TIMEOUT 5400 with 3,600 s of gate slack
TOTAL_BUDGET="${TOTAL_BUDGET:-32400}"     # 9 h: clears a 4-phase slate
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
UNBUILT=$(python3 - <<'PY'
import re, subprocess, sys
out = subprocess.run([sys.executable, "hetero_replay.py", "--part-b", "--audit"],
                     capture_output=True, text=True).stdout
ids = re.findall(r"^\s*([A-Z]\d*[a-z]?)\s+UNBUILT", out, re.M)
print(ids[0] if ids else "")
PY
)
if [ -n "$UNBUILT" ]; then
  python3 hetero_replay.py --part-b --item "$UNBUILT" --expect unlanded > /tmp/launch06_ctl.txt 2>&1
  if [ $? -ne 0 ]; then echo "[launch06] HALT: $UNBUILT reads GREEN -- an unbuilt item whose checks pass is rule 0 broken"; tail -12 /tmp/launch06_ctl.txt; exit 1; fi
  echo "           $UNBUILT (derived, not hard-coded) reads red as it must"
else
  echo "           no UNBUILT item in the slate -- the control has nothing to control with"
fi

echo "[launch06] gate 4/4  funding slack (read this, do not skip it)"
# The dry-run MUST be run at the SAME clock as the launch. hetero_overnight's default
# --item-timeout is 12600, which is zero-slack for a TIMEOUT 3,600/5,400 item (trap 26), so a
# dry-run at the default reports "WILL RUN WITH NO GATE SLACK" for a slate that launches fine
# at 16200 -- a gate that cries wolf at the moment of launch is a gate an operator routes
# around. Pass the real number.
python3 hetero_overnight.py "${MANIFESTS[@]}" --item-timeout "$ITEM_TIMEOUT" \
    --total-budget "$TOTAL_BUDGET" --dry-run > /tmp/launch06_dry.txt 2>&1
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
setsid nohup systemd-inhibit --what=idle:sleep --who=hetero-overnight \
    --why="phase 0.6 rounds" \
  python3 hetero_overnight.py "${MANIFESTS[@]}" \
    --xvfb --item-timeout "$ITEM_TIMEOUT" --total-budget "$TOTAL_BUDGET" --yes \
  > /tmp/overnight_06.out 2>&1 < /dev/null &
disown
sleep 3
echo "[launch06] launched. Log: /tmp/overnight_06.out"
echo "[launch06] watch:  tail -f /tmp/overnight_06.out"
echo "[launch06]        python3 hetero_overnight.py --status"
echo "[launch06] stop:  ./hetero_stop.sh"
