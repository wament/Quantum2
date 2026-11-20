#!/usr/bin/env bash
# hetero_stop.sh -- end the run EARLY, without wrecking the tree.
#
#   ./hetero_stop.sh
#
# Why a script and not `kill $PID`: the queue spawns a driver, which spawns `clite` legs. Killing
# only the parent leaves the legs ALIVE and writing, and a leg killed mid-write leaves the tree
# dirty -- which self-cancels every item behind it. So: signal the whole process GROUP, with
# TERM (not KILL), then verify nothing survived, then show you what the tree looks like.
#
# The lock at /tmp/hetero_overnight.lock is fcntl.flock: the kernel released it when the holder
# died. Deleting it is never the fix.
set -uo pipefail

REPO="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$REPO"

mapfile -t PIDS < <(pgrep -f 'python3 hetero_overnight\.py' 2>/dev/null | while read -r p; do
  c=$(ps -o cmd= -p "$p" 2>/dev/null)
  # A `--status` / `--dry-run` invocation matches the same pattern, and its process group is the
  # operator's INTERACTIVE SHELL. Terminating that group kills their terminal, not the queue.
  case "$c" in *--status*|*--dry-run*) continue ;; esac
  case "$c" in bash*|*/bin/bash*|*sh\ -c*) continue ;; esac   # shell wrappers, not the queue
  echo "$p"
done)
if [ "${#PIDS[@]}" -eq 0 ]; then
  echo "no queue running."
  python3 hetero_overnight.py --status 2>/dev/null | head -6 || true
  exit 0
fi

SELF_PGID=$(ps -o pgid= -p $$ 2>/dev/null | tr -d ' ')
PGIDS=$(ps -o pgid= -p "${PIDS[@]}" 2>/dev/null | tr -d ' ' | sort -u)
echo "queue pid(s): ${PIDS[*]}"
echo "process group(s): $PGIDS"
echo "sending TERM to the GROUPS (not KILL -- a leg killed mid-write leaves the tree dirty)..."
for g in $PGIDS; do
  if [ "$g" = "$SELF_PGID" ]; then
    echo "  REFUSING group $g: that is this script's own process group."
    continue
  fi
  LEADER=$(ps -o cmd= -p "$g" 2>/dev/null)
  case "$LEADER" in
    bash*|*/bin/bash*|*sh\ -c*|*"-"*)
      echo "  REFUSING group $g: its leader is a shell ($LEADER), not the queue."
      continue ;;
  esac
  kill -TERM "-$g" 2>/dev/null || true
done

for i in $(seq 1 18); do
  sleep 5
  if ! pgrep -f 'python3 hetero_overnight\.py' >/dev/null; then
    echo "queue gone after $(( i * 5 ))s"
    break
  fi
  [ "$i" -eq 18 ] && echo "STILL ALIVE after 90s -- inspect before escalating, do not reach for -9"
done

echo
echo "=== survivors (clite legs and drivers die with the group; these should be empty) ==="
ps -eo pid,pgid,etime,pcpu,cmd | grep -E 'hetero_phase\.py|hetero_orch\.py|clite' | grep -v grep || echo "  none"

echo
echo "=== the tree, exactly as the stop left it ==="
git status --porcelain || true
DIRTY=$(git status --porcelain | wc -l)
if [ "$DIRTY" -gt 0 ]; then
  echo "  $DIRTY dirty file(s). A dirty tree at an item's start is a HALT condition, so the next"
  echo "  launch will stop on it. Decide deliberately: commit the in-flight work, stash it, or"
  echo "  discard it -- after reading the preserved copy in ~/.cache/hetero_phase/halted/."
else
  echo "  clean"
fi

echo
echo "=== work preserved by --cascade (read before discarding) ==="
ls -1t ~/.cache/hetero_phase/halted/ 2>/dev/null | head -5 || echo "  none"

cat <<'RECIPE'

=== RESUME RECIPE -- read this before relaunching ===

The driver has NO "skip items already DONE" mechanism. Selection is --from / --only /
--max-items, plus the manifest's own DRIVER key. So relaunching the same slate RE-DISPATCHES
tonight's finished items as full planner+coder rounds (~1 h each). That is exactly how four
landed items once cost ~4.4 h of redone work.

Mark them landed, and the same launch costs seconds instead:

  1. Prove each item that completed tonight, by replaying ITS OWN postchecks:
       python3 hetero_replay.py --part-b --item <ID> --expect landed
     exit 0 = fully green under its own checks. Green under its checks + a FAIL score means the
     CHECKER was wrong, not the work -- do not "fix" working code to satisfy a broken check.

  2. For each one that is green, add to its ```step0 block:
         DRIVER: verify
     and make sure it does NOT carry `STATUS: landed` -- hetero_phase.py tests STATUS BEFORE
     DRIVER, so STATUS short-circuits to an unmeasured DONE and prints postchecks it never runs.

  3. Commit that manifest change, then relaunch:
         ./hetero_launch.sh 10 --go

  Targeted resume instead: --only B4b,B4c  (repeatable), or --from B4b with ONE manifest --
  --from plus several manifests exits 1.

RECIPE
