#!/usr/bin/env bash
# hetero_stop.sh -- end the run EARLY, without wrecking the tree.
#
#   hetero/bin/hetero_stop.sh          # TERM everything, escalate to KILL only on survivors
#   hetero/bin/hetero_stop.sh --hard   # KILL at once (a leg wedged in a write will not take TERM)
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
# ============================================================================================
# v3 (2026-11-22) -- the operator's "it failed to stop all of the agents AGAIN" report,
# reproduced on this box against the real topology (queue -> driver -> leg, leg spawned with
# start_new_session=True). v2 derived its kill set from exactly ONE source: the descendant tree
# of a LIVE `python3 hetero/lib/hetero_overnight.py`. Two holes, both fatal, both measured here:
#
#   1. THE EARLY EXIT. With no live queue matched, v2 printed "no queue running." and `exit 0`
#      -- WITHOUT ever looking for a leg. That is precisely the state in which a leg is
#      guaranteed to be standing alone: the queue parent is dead, so the leg is reparented to
#      init and is a session leader in its own group, invisible to the queue pattern. The
#      reproduction on this box: kill the queue parent, run `hetero/bin/hetero_stop.sh --hard`, and it
#      printed "no queue running." and exited 0 while the leg kept streaming tokens. The header
#      of this file warns that after the queue dies the legs are reparented to init and the
#      parent chain is gone -- and the early-exit path then did exactly the thing the header
#      forbids. A stop that reports success over a live leg is the original bug wearing this
#      script's own clothes.
#   2. `--hard` NEVER VERIFIES. The wait/escalate loop sits inside `if [ "$HARD" = 0 ]`, so
#      --hard fires KILL at the groups it found, prints a survivor list, and exits 0. Nothing
#      acts on that list, and the exit code never says no. "I thought everything was
#      terminated" is exactly the shape of that exit code.
#
# v3:
#   * builds the kill set from TWO sources -- the live queue's tree AND an independent SWEEP of
#     the harness's own process signatures, so an orphan is in the set by its OWN name, not by
#     its dead parent;
#   * never early-exits: "no queue running" is now the moment the sweep matters MOST;
#   * re-sweeps during verification, so a leg that spawns mid-stop is still caught;
#   * verifies in BOTH modes, escalates, and exits NON-ZERO naming every survivor. The VERDICT
#     line is the contract: an operator must never read a paragraph to learn if the GPU is busy.
# ============================================================================================
#
# What is NEVER in the kill set:
#   * the GPU servers (serve/server.py @ :8080 / :8787): not descendants of the queue, shared,
#     and probed by hetero_healthcheck.py. Killing the CLIENT stops the in-flight request;
#     killing the server costs a restart and breaks the next launch.
#   * an interactive Cline session (the operator's own, in the IDE): the sweep anchors on the
#     ROLE CONFIG DIRS -- `--config .../.cline-worker` / `.cline-planner` -- which only a
#     harness leg carries. Matching the bare word `clite` would reach into the operator's own
#     editor session, which is exactly what the operator is typing in while they read this.
#   * the operator's shell: a `--status` / `--dry-run` invocation matches the queue pattern and
#     runs in the operator's INTERACTIVE group (v1 would have TERMed the terminal).
#   * this script's own group, and any group led by a shell.
#
# The lock at /tmp/hetero_overnight.lock is fcntl.flock: the kernel released it when the holder
# died. Deleting it is never the fix.
# ============================================================================================
# sh -> bash re-exec guard. MUST stay the first executable statement.
#
# WHY: /bin/sh on this box is dash, and `sh hetero_stop.sh` died with
#   hetero_stop.sh: 66: set: Illegal option -o pipefail
# In dash that error is NOT fatal: the script kept going and died later at
# `declare -A`, so the operator saw an error line and NO stop -- the exact shape
# of "I ran the stop script and the leg kept generating tokens", which is the
# failure this file exists to prevent. A stop tool that does not run is a stop
# tool that lies.
#
# Everything below is bash-only: `set -o pipefail`, mapfile, `declare -A`,
# `local -A`, `${!SEEN[@]}`, `${BASH_SOURCE[0]}`. Re-exec under bash BEFORE dash
# parses any of it: `exec` replaces this shell, so dash never reaches that
# syntax. The test is POSIX and safe under `set -u`.
#
# The two guards keep the failure honest: `sh < hetero_stop.sh` arrives with an
# EMPTY $0 (nothing to re-exec), and a box without bash cannot exec at all. Both
# exit non-zero with a reason -- for a safety tool, silence at exit 0 is a lie.
if [ -z "${BASH_VERSION:-}" ]; then
  if [ ! -f "$0" ]; then
    echo "hetero_stop.sh: needs bash and cannot find its own file to re-exec (invoked through a pipe?). Run it as ./hetero_stop.sh, or bash hetero_stop.sh" >&2
    exit 2
  fi
  command -v bash >/dev/null 2>&1 || { echo "hetero_stop.sh: needs bash, which is not on PATH" >&2; exit 2; }
  exec bash "$0" "$@"
fi

set -uo pipefail

REPO="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$REPO"
HARD=0
[ "${1:-}" = "--hard" ] && HARD=1

# ---- the signatures -----------------------------------------------------------------------
# A harness process, by its OWN name. The three drivers by argv; a leg by the role config dir
# it is pinned to (hetero_orch.py:117 passes --config/--data-dir, and the node wrapper's
# spawnSync child inherits the same argv, so the real Bun binary that holds the GPU is matched
# by the same pattern as its wrapper).
#
# `[^ ]*` between the interpreter and the module name is NOT decoration -- it is the whole
# match. The launchers invoke `python3 "$LIB/hetero_overnight.py"`, so the command line is
# `python3 /abs/path/hetero/lib/hetero_overnight.py`. The pre-2026-11-26 signature
# `python3? (hetero_overnight|...)\.py` demanded the bare name right after the space, so after
# the move it matched NOTHING: the operator ran the stop script, it reported no queue, and the
# queue kept running on the GPU. A safety tool that silently stops matching is worse than no
# safety tool, because the operator believes they stopped it. Pinned by a control in
# hetero_selftest.py that feeds this pattern the invocation the launcher really emits.
SWEEP='python3? [^ ]*(hetero_overnight|hetero_phase|hetero_orch)\.py|--config [^ ]*\.cline-(worker|planner)'

# The sweep, as pids. `pgrep -f` self-excludes, so the pattern cannot match its own search --
# the ledger's other self-match (a hand-written `pkill -f 'python3 hetero/lib/hetero_overnight.py
# --status'` killed the shell that ran it) is why this is a function and not an inline pkill.
sweep() {
  pgrep -f "$SWEEP" 2>/dev/null | while read -r p; do
    case "$p" in ''|*[!0-9]*) continue ;; esac
    c=$(ps -o cmd= -p "$p" 2>/dev/null) || continue
    # The shared servers, the operator's probes, and this script are never targets.
    case "$c" in *serve/server.py*|*--status*|*--dry-run*|*hetero_stop.sh*) continue ;; esac
    echo "$p"
  done
}

# ---- the live queue, as the roots of a tree ------------------------------------------------
# Same `[^ ]*` rule as SWEEP: the queue runs from hetero/lib, not from the repo root.
mapfile -t QROOTS < <(pgrep -f 'python3 [^ ]*hetero_overnight\.py' 2>/dev/null | while read -r p; do
  c=$(ps -o cmd= -p "$p" 2>/dev/null)
  # A `--status` / `--dry-run` invocation matches the same pattern, and its process group is the
  # operator's INTERACTIVE SHELL. Terminating that group kills their terminal, not the queue.
  case "$c" in *--status*|*--dry-run*) continue ;; esac
  case "$c" in bash*|*/bin/bash*|*sh\ -c*) continue ;; esac   # shell wrappers, not the queue
  echo "$p"
done)
if [ "${#QROOTS[@]}" -eq 0 ]; then
  echo "no live queue. That is the state in which an ORPHANED leg lives: the parent is gone, the"
  echo "leg is a session leader in its own group, and the queue pattern cannot see it. The SWEEP"
  echo "is what stops it. v2 printed 'no queue running.' and exited 0 right here, with a leg"
  echo "generating tokens -- that is the report this version exists to answer."
fi

# ---- snapshot the descendant tree BEFORE signalling: the whole point of this script ----------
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

# ---- the kill set: the queue's tree AND every harness process by its own name --------------
declare -A SEEN=()
# `$(sweep)` is deliberately UNQUOTED: sweep emits one pid per line, and word splitting is what
# turns that into N words. `for p in "$(sweep)"` passes the whole list as ONE word, the digit
# guard rejects it (a space is not a digit), and the sweep contributes NOTHING -- measured on
# bash 5.2, where the orphan then survived the first signal and died only on the 15s escalation.
# sweep() prints digits only, so unquoted splitting cannot glob or split on IFS tricks.
for p in "${QROOTS[@]}" $(sweep); do
  case "$p" in ''|*[!0-9]*) continue ;; esac
  SEEN["$p"]=1
done
# Walk the descendants of everything found above. The sweep already names an orphan; the walk
# adds the node wrapper's children and any Xvfb / build child the queue hung below itself.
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

echo "queue pid(s): ${QROOTS[*]:-none}"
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
echo "sending $SIG to every group AND every recorded pid in the tree. TERM is the default"
echo "because the driver reports and the queue commits; KILL mid-write leaves the tree exactly"
echo "as the coder left it, which is how the 2026-11-20 night began and why --cascade had to"
echo "preserve 11 attempts."
for g in $TGIDS; do
  LEADER=$(ps -o cmd= -p "$g" 2>/dev/null)
  case "$LEADER" in
    bash*|*/bin/bash*|*sh\ -c*|"-"*)
      echo "  REFUSING group $g: its leader is a shell (${LEADER:0:40}), not the queue."
      continue ;;
  esac
  kill -"$SIG" "-$g" 2>/dev/null && echo "  $SIG -> group $g" \
    || echo "  $SIG -> group $g did not take (no such group?)"
done
# The pid pass is not redundant with the group pass: a group whose leader is a shell is REFUSED
# above, and a leg reparented to init can sit in a group this script cannot name. The pid is the
# only handle that survives the parent's death, so every recorded pid is signalled directly too.
for p in "${!SEEN[@]}"; do
  kill -"$SIG" "$p" 2>/dev/null || true
done

# ---- verify. BOTH modes, including --hard -------------------------------------------------
# v2 ran this loop only when HARD=0, so `--hard` never checked that anything died. The sweep is
# re-run on every poll: a leg that spawns between the first sweep and now is still a target, and
# a driver mid-dispatch can start one.
GRACE=60; [ "$HARD" = 1 ] && GRACE=15
STEPS=$(( GRACE / 5 ))
N=0
for i in $(seq 1 $STEPS); do
  sleep 5
  for p in $(sweep); do [ -n "${SEEN[$p]:-}" ] || SEEN["$p"]=1; done
  N=$(alive)
  [ "$N" -eq 0 ] && { echo "the whole tree is gone after $(( i * 5 ))s"; break; }
  if [ "$i" -eq "$STEPS" ]; then
    if [ "$SIG" = TERM ]; then
      echo "$N process(es) survived ${GRACE}s of TERM -- escalating to KILL on the RECORDED pids only"
      for p in "${!SEEN[@]}"; do kill -KILL "$p" 2>/dev/null || true; done
      sleep 3
    else
      echo "$N process(es) survived ${GRACE}s of KILL -- re-sweeping by name, not by parent"
      for p in $(sweep); do kill -KILL "$p" 2>/dev/null || true; done
      sleep 3
    fi
  fi
done

echo
echo "=== survivors. CHECK THE LEGS, NOT THE PARENT ==="
# The first version of this script checked only `pgrep -f python3 hetero/lib/hetero_overnight.py`. The
# parent died in 5s, the script printed "queue gone after 5s", and the leg ran on generating
# tokens. A stop that verifies the parent is a stop that reports a clean halt while inference
# is still burning GPU -- so the check has to name the legs, and has to name them by their OWN
# signature, because after the parent dies that is all there is.
ps -eo pid,pgid,etime,pcpu,cmd | grep -E 'hetero_phase\.py|hetero_orch\.py|bin/clite' \
  | grep -v grep || echo "  none"
SURV=()
for p in $(sweep); do SURV+=("$p"); done

echo
echo "=== GPU servers, left ALONE on purpose (the client dying stops the request) ==="
pgrep -af 'serve/server\.py' 2>/dev/null | cut -c1-112 | head -4 || echo "  none"

echo
if [ "${#SURV[@]}" -gt 0 ]; then
  echo "VERDICT: NOT STOPPED -- ${#SURV[@]} harness process(es) still alive:"
  for p in "${SURV[@]}"; do ps -o pid=,pgid=,etime=,pcpu=,cmd= -p "$p" 2>/dev/null | cut -c1-112; done
  echo "  The GPU may still be generating tokens. This exit is NON-ZERO on purpose: a stop that"
  echo "  exits 0 over a live leg is how an operator ends up believing a run is over. Read the"
  echo "  pids above, then kill them by pid -- NOT with a pkill -f that matches your own shell."
  exit 1
fi
echo "VERDICT: all clear -- no queue, no driver, no orchestrator, no clite leg."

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
       python3 "$LIB/hetero_replay.py" --part-b --audit
     LANDED         all green AND a prior attempt proves the checks could go red -> mark it
     VACUOUS-GREEN  all green, never dispatched -> MUST dispatch; those greens are guards
     PARTIAL        some green + a prior attempt on record -> seeded, not rebuilt
     UNBUILT        no feature check green -> dispatch blind
     NO-CHECKS      declares no POSTCHECK block -> never trust it as done
     The classes are not a guess: a green check on an item that never ran is a GUARD, not a
     feature (rule 0). B6b shows 4/7 green and has never been dispatched.

  2. Mark the proven ones -- writes `DRIVER: verify` into the step0 block, fence-safe:
       python3 "$LIB/hetero_replay.py" --part-b --mark --yes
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

