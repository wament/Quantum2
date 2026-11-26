#!/usr/bin/env bash
# hetero_launch.sh -- tonight's Part B launch, with every gate in front of it.
#
#   hetero/bin/hetero_launch.sh              # REHEARSE: run all gates, print the exact command, launch nothing
#   hetero/bin/hetero_launch.sh 10 --go      # LAUNCH a ~10-hour dispatch window, unattended
#
# It refuses to launch on a red gate. That is the point: hetero_phase.py runs the healthcheck in
# every item's preflight, so a launch that starts broken dies item by item hours in, when the
# diagnosis is expensive and the tree is dirty.
#
# Budget arithmetic, stated up front because it surprises people:
#   --total-budget is a DISPATCH GATE, not a clock. It is checked before each dispatch and never
#   interrupts a running item. So a 10 h window can run up to --item-timeout (12,600 s = 3.5 h)
#   past the 10th hour, worst case. Size it to clear the last item you want, and stop it by hand
#   with hetero/bin/hetero_stop.sh if you want a hard end.
#   --item-timeout 12600 is the MINIMUM that funds the slate: B4b's TIMEOUT 5400 needs
#   2*5400 + 900 gate reserve + 900 kill margin = 12600. Lower it and B4b prints WILL NOT RUN.
# ---------------------------------------------------------------------------
# sh -> bash re-exec guard. MUST stay the first executable statement.
#
# WHY: /bin/sh on this box is dash, and `sh hetero_launch.sh` dies at
# `set -euo pipefail` with "Illegal option -o pipefail". In dash that is NOT
# fatal -- it prints and keeps going, so a launcher ran half-understood.
# Everything below is bash-only: ${BASH_SOURCE[0]}, arrays, `[[`. Re-exec under
# bash BEFORE dash parses any of it; the test is POSIX and safe under `set -u`.
# The guards cover `sh < script` (empty $0) and a box with no bash: both exit
# non-zero with a reason instead of exec'ing a nothing.
if [ -z "${BASH_VERSION:-}" ]; then
  if [ ! -f "$0" ]; then
    echo "hetero_launch.sh: needs bash and cannot find its own file to re-exec (invoked through a pipe?). Run it as ./hetero_launch.sh, or bash hetero_launch.sh" >&2
    exit 2
  fi
  command -v bash >/dev/null 2>&1 || { echo "hetero_launch.sh: needs bash, which is not on PATH" >&2; exit 2; }
  exec bash "$0" "$@"
fi

set -euo pipefail

HOURS="${1:-10}"
GO="${2:-}"
# REPO ANCHOR: this script moved into hetero/bin on 2026-11-26, so its own directory is NOT
# the repo. Resolve two levels up, and export LIB for any python that runs under this shell.
SELF_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO="$(cd "$SELF_DIR/../.." && pwd)"
LIB="$REPO/hetero/lib"
export HETERO_LIB="$LIB"
BUDGET=$(( HOURS * 3600 ))
STAMP="$(date -u +%Y%m%d-%H%M%SZ)"
PLAN="/tmp/partb_plan_${STAMP}.txt"
LOG="/tmp/overnight_${STAMP}.out"
LINKED_LOG="/tmp/overnight.out"

cd "$REPO"
export PATH="$HOME/.local/bin:$PATH"          # clite is NOT on a non-login shell's PATH
set -a; source "$REPO/hetero/.hetero.env"; set +a

echo "== 0/5 re-measure every READ_BUDGET claim from the tree (trap 40) =="
# The read-budget probe BLOCKS a launch on an under-billed claim, and a claim rots the day
# an item lands and grows a file a later manifest quotes. The numbers are bytes//4, so they
# are measured here. hetero_phase.py's preflight() runs the same cure per item.
python3 "$LIB/hetero_requote.py"
echo
echo "== 1/5 preflight gate =="
python3 "$LIB/hetero_healthcheck.py"
echo
echo "== 2/5 is 'landed' real? (replay the items' OWN postchecks) =="
python3 "$LIB/hetero_replay.py" --part-b --verify-rows --expect landed | tail -8
echo
echo "== 3/5 can the gate go red? (rule-0 control on an item the audit says is UNBUILT) =="
# The control item must be derived, not hard-coded. It used to be B2c; B2c landed, and a control
# aimed at a landed item goes red for the WRONG reason -- it would block the launch while proving
# nothing. Ask the audit for an item with no feature check green and control with that one. When
# the slate is fully landed there is nothing to control with, and the gate says so out loud
# rather than silently passing.
UNBUILT=$(python3 "$LIB/hetero_replay.py" --part-b --audit 2>/dev/null | awk '$2=="UNBUILT"{print $1; exit}')
if [ -n "$UNBUILT" ]; then
  echo "  control item: $UNBUILT (audit class UNBUILT)"
  python3 "$LIB/hetero_replay.py" --part-b --item "$UNBUILT" --expect unlanded | tail -3
else
  echo "  NO unbuilt item in the slate -- every item has at least one feature check green, so"
  echo "  this gate has nothing to prove. If that is not what you expect, the audit is lying."
fi
echo
echo "== 4/5 the landed audit: what is already built, and what a relaunch would burn =="
# The queue knows what a round SCORED, never what the tree CONTAINS. One night ended with
# 6.0h of landed work (B3, B4a, B5a) still declared as full rounds. This is the moment that
# can still change the plan -- before any leg runs.
python3 "$LIB/hetero_replay.py" --part-b --audit | tail -22
echo
echo "== the plan it will run =="
python3 "$LIB/hetero_overnight.py" --part-b --dry-run > "$PLAN" 2>&1
grep -E '^  B' "$PLAN"
V=$(grep -cE '^  B[0-9]+[a-z]?: verify' "$PLAN" || true)
R=$(grep -cE '^  B[0-9]+[a-z]?: round' "$PLAN" || true)
echo
echo "   plan: $V verify row(s) (seconds each) + $R round row(s)"

if grep -q 'WILL NOT RUN' "$PLAN"; then
  echo
  echo "REFUSING: an item is unfunded at --item-timeout. The plan says what to raise it to:"
  grep 'WILL NOT RUN' "$PLAN"
  exit 1
fi
if ! python3 "$LIB/hetero_overnight.py" --status 2>/dev/null | head -1 | grep -q 'NOT RUNNING'; then
  echo
  echo "REFUSING: a queue is already running. Watch it with --status, or stop it with hetero/bin/hetero_stop.sh"
  exit 1
fi

CMD=(systemd-inhibit --what=idle:sleep --who=hetero-overnight --why="Part B ${HOURS}h slate"
     python3 "$LIB/hetero_overnight.py" --part-b
     --cascade --retry-passes 1 --xvfb
     --item-timeout 12600 --total-budget "$BUDGET" --yes)

echo
echo "The command (copy-pasteable, quoted):"
printf '  '; printf '%q ' "${CMD[@]}"; printf '> %s 2>&1 &\n' "$LOG"
echo
echo "Dispatch window: ${HOURS} h (${BUDGET} s). Worst-case tail: +12,600 s (3.5 h) for the last item."
echo "Watch:  tail -f $LINKED_LOG"
echo "        python3 hetero/lib/hetero_overnight.py --status"
echo "Stop:   hetero/bin/hetero_stop.sh        # walks the tree: the queue AND every clite leg's own session"

if [ "$GO" != "--go" ]; then
  echo
  echo "REHEARSAL ONLY -- nothing launched. Re-run with: hetero/bin/hetero_launch.sh $HOURS --go"
  exit 0
fi

echo
echo "Launching in 10 seconds (Ctrl-C to abort)..."
sleep 10
setsid nohup "${CMD[@]}" > "$LOG" 2>&1 < /dev/null &
sleep 3
ln -sf "$LOG" "$LINKED_LOG"
echo "launched -> $LOG"
python3 "$LIB/hetero_overnight.py" --status 2>/dev/null | head -4 || true
ps -eo pid,pgid,etime,pcpu,cmd | grep -E 'hetero_overnight\.py' | grep -v grep || true
echo
echo "Stop safely any time with: hetero/bin/hetero_stop.sh   (--hard = KILL at once)"
echo "  A leg is a session leader in its OWN group (hetero_phase.py:760), so killing the queue's"
echo "  group alone leaves it generating tokens. The script walks the whole tree and checks the legs."
