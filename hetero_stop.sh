#!/usr/bin/env bash
# hetero_stop.sh -- end the run EARLY, without wrecking the tree.
#
#   ./hetero_stop.sh          # TERM everything, escalate to KILL only on survivors
#   ./hetero_stop.sh --hard   # KILL at once (a leg wedged in a write will not take TERM)
#
# WHY A SCRIPT AND NOT `kill $PID`: the queue spawns a driver, which spawns `clite` legs, and
# hetero_phase.py:758 spawns every leg with start_new_session=True -- so each leg is a SESSION
# LEADER in its OWN process group. `kill -TERM -<queue group>` CANNOT reach it. The split is
# deliberate on the driver's side: it needs the leg in its own group so its watchdog can
# os.killpg the whole node subtree (hetero_phase.py:796). What was wrong is the assumption that
# ONE group covers the run. The 2026-11-21 report: the queue died, this script printed "queue
# gone after 5s", and the leg kept streaming tokens from the GPU server until the operator
# killed the LLM by hand. Nothing in the harness installs a signal handler (grep
# signal.signal hetero_*.py: zero hits), so TERM killed the parent and ORPHANED the leg.
#
# So: snapshot the DESCENDANT TREE FIRST. After the queue dies, legs are reparented to init and
# the parent chain is gone -- you cannot find them afterwards, which is why a stop that signals
# first and looks second always misses them.
#
# The GPU servers (localhost:8080 / :8989) are NEVER in this set: they are not descendants of
# the queue, they are shared, and hetero_healthcheck.py probes them. Killing the CLIENT stops
# the in-flight request; killing the server costs a restart and breaks the next launch.
#
# The lock at /tmp/hetero_overnight.lock is fcntl.flock: the kernel released it when the holder
# died. Deleting it is never the fix.
set -uo pipefail

REPO="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$REPO"
HARD=0
[ "${1:-}" = "--hard" ] && HARD=1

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

# ---- snapshot the descendant tree BEFORE signalling: the whole point of this script ----
# TWO traps this block had to learn the hard way:
#  1. `GROUPS` is a BASH BUILT-IN (the array of the current user's group ids). Assigning to it
#     is SILENTLY IGNORED, so the first version of this signalled group "1000" -- the operator's
#     GID -- and nothing else: it reported "3 processes in 1 group", killed no leg, and only
#     stopped inference via the 60s KILL escalation. Never name a variable GROUPS.
#  2. Deriving a pid's group with a per-pid `ps -o pgid= -p "$p"` is selector-list semantics on
#     padded output. Use ONE `ps -eo pid=,ppid=,pgid=` snapshot parsed by columns: a dead pid is
#     simply absent from the map, and no selector can silently widen to "all my processes".
declare -A PP=() PG=() KIDS=()
while read -r _pid _ppid _pgid; do
  case "$_pid" in ''|*[!0-9]*) continue ;; esac
  PP["$_pid"]="$_ppid"; PG["$_pid"]="$_pgid"
  KIDS["$_ppid"]="${KIDS[$_ppid]:-} $_pid"
done < <(ps -eo pid=,ppid=,pgid= 2>/dev/null)

declare -A SEEN=()
for p in "${PIDS[@]}"; do
  case "$p" in ''|*[!0-9]*) continue ;; esac
  SEEN["$p"]=1
done
while :; do
  NEW=0
  for p in "${!SEEN[@]}"; do
    for c in ${KIDS[$p]:-}; do
      [ "$c" = "$$" ] && continue
      [ -n "${SEEN[$c]:-}" ] && continue
      SEEN["$c"]=1; NEW=1
    done
  done
  [ "$NEW" -eq 0 ] && break
done

SELF_PGID="${PG[$$]:-0}"
TGIDS=""
for p in "${!SEEN[@]}"; do
  g="${PG[$p]:-}"
  case "$g" in ''|*[!0-9]*) continue ;; esac   # a pid absent from the snapshot is DEAD
  [ "$g" = "$SELF_PGID" ] && continue          # never signal this script's own group
  [ "$g" = "0" ] && continue
  TGIDS="$TGIDS $g"
done
TGIDS=$(printf '%s\n' $TGIDS | sort -un | tr '\n' ' ')

echo "queue pid(s): ${PIDS[*]}"
echo "the tree it will stop: ${#SEEN[@]} process(es) in $(echo $TGIDS | wc -w) group(s)"
for p in "${!SEEN[@]}"; do
  ps -o pid=,pgid=,etime=,cmd= -p "$p" 2>/dev/null | cut -c1-112
done
echo "  ^ legs in their OWN session are why this walks the tree: a group signal aimed at the"
echo "    queue alone misses every one of them, and the leg is the thing holding the GPU."

# A pid that has EXITED but not been REAPED is a zombie, and `kill -0` succeeds on a zombie --
# so counting liveness with kill -0 makes a stop wait on a corpse. That is not a test artifact:
# a queue started with `&` from a shell that never reaps, or a driver whose parent is a launcher
# still in the loop, leaves exactly this. Count only pids that are present AND not in state Z.
alive() {
  local n=0 p st
  local -A ST=()
  while read -r p st; do
    case "$p" in ''|*[!0-9]*) continue ;; esac
    ST["$p"]="$st"
  done < <(ps -eo pid=,stat= 2>/dev/null)
  for p in "${!SEEN[@]}"; do
    [ -n "${ST[$p]:-}" ] || continue           # absent from the snapshot = dead and reaped
    case "${ST[$p]}" in Z*) continue ;; esac   # zombie = dead, awaiting a reap
    n=$((n + 1))
  done
  echo "$n"
}

SIG=TERM
[ "$HARD" = 1 ] && SIG=KILL
echo "sending $SIG to every group in the tree. TERM is the default because the driver reports"
echo "and the queue commits; KILL mid-write leaves the tree exactly as the coder left it, which"
echo "is how the 2026-11-20 night began and why --cascade had to preserve 11 attempts."
for g in $TGIDS; do
  LEADER=$(ps -o cmd= -p "$g" 2>/dev/null)
  case "$LEADER" in
    bash*|*/bin/bash*|*sh\ -c*|"-"*)
      echo "  REFUSING group $g: its leader is a shell (${LEADER:0:40}), not the queue."
      continue ;;
  esac
  kill -"$SIG" "-$g" 2>/dev/null && echo "  $SIG -> group $g" \
    || echo "  $SIG -> group $g FAILED (no such group?)"
done

if [ "$HARD" = 0 ]; then
  for i in $(seq 1 12); do
    sleep 5
    N=$(alive)
    [ "$N" -eq 0 ] && { echo "the whole tree is gone after $(( i * 5 ))s"; break; }
    if [ "$i" -eq 12 ]; then
      echo "$N process(es) survived 60s of TERM -- escalating to KILL on the RECORDED pids only"
      for p in "${!SEEN[@]}"; do kill -KILL "$p" 2>/dev/null || true; done
      sleep 3
    fi
  done
fi

echo
echo "=== survivors. CHECK THE LEGS, NOT THE PARENT ==="
# The first version of this script checked only `pgrep -f python3 hetero_overnight.py`. The
# parent died in 5s, the script printed "queue gone after 5s", and the leg ran on generating
# tokens. A stop that verifies the parent is a stop that reports a clean halt while inference
# is still burning GPU -- so the check has to name the legs.
ps -eo pid,pgid,etime,pcpu,cmd | grep -E 'hetero_phase\.py|hetero_orch\.py|bin/clite' \
  | grep -v grep || echo "  none"

echo
echo "=== GPU servers, left ALONE on purpose (the client dying stops the request) ==="
pgrep -af 'serve/server\.py' 2>/dev/null | cut -c1-112 | head -4 || echo "  none"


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

=== RESUME RECIPE -- the landed audit does this for you now ===

Relaunching the same slate used to RE-DISPATCH finished items as full ~1 h rounds. One real
night ended with 6.0 h of landed work (B3, B4a, B5a) still declared as full rounds, and the
item that had landed 5/6 green was dispatched to rebuild all 6. The harness now measures the
TREE instead of trusting the score:

  1. See what is built, and what a relaunch would burn:
       python3 hetero_replay.py --part-b --audit
     LANDED         all green AND a prior attempt proves the checks could go red -> mark it
     VACUOUS-GREEN  all green, never dispatched -> MUST dispatch; those greens are guards
     PARTIAL        some green + a prior attempt on record -> seeded, not rebuilt
     UNBUILT        no feature check green -> dispatch blind
     NO-CHECKS      declares no POSTCHECK block -> never trust it as done
     The classes are not a guess: a green check on an item that never ran is a GUARD, not a
     feature (rule 0). B6b shows 4/7 green and has never been dispatched.

  2. Mark the proven ones -- writes `DRIVER: verify` into the step0 block, fence-safe:
       python3 hetero_replay.py --part-b --mark --yes
     Never add `STATUS: landed`: hetero_phase.py tests STATUS BEFORE DRIVER, so STATUS
     short-circuits to an unmeasured DONE and prints postchecks it never runs.

  3. Commit, then relaunch:
       git add -A && git commit -m 'chore(0.5 B): mark landed items DRIVER: verify'
       ./hetero_launch.sh 10            # rehearse; gate 4/4 prints the audit
       ./hetero_launch.sh 10 --go

  You do not have to do any of it by hand. hetero_launch.sh runs the audit as a launch gate,
  and hetero_phase.py re-audits every item that has a prior attempt BEFORE dispatching: all
  green scores DONE with ZERO agent legs and marks itself, partial seeds the round with "these
  N are green, do not rebuild them; make exactly this red check green". The planner MAY amend
  its own block to finish partial work (widen SCOPE, add a POSTCHECK, raise TIMEOUT); it may
  NOT shrink its own gate -- removing or weakening a POSTCHECK, or dropping a DO_NOT_TOUCH
  entry, is a hard FAIL.

  Green under its own postchecks + a FAIL score = the CHECKER was wrong, not the work. That has
  happened four times (B1a, B1b, B3, B5a). Do not "fix" working code to satisfy a broken check.

  Targeted resume: --only B4b,B4c (repeatable), or --from B4b with ONE manifest -- --from plus
  several manifests exits 1.

RECIPE

