#!/usr/bin/env bash
# homo_stop.sh -- end a homo 0.8 night EARLY, without wrecking the tree.
#
#   homo/bin/homo_stop.sh          # TERM everything, escalate to KILL only on survivors
#   homo/bin/homo_stop.sh --hard   # KILL at once (a leg wedged in a write will not take TERM)
#
# WHY A SCRIPT AND NOT `kill $(cat /tmp/homo_launch08.lock)` (hetero_stop.sh v3's lesson, same box):
# homo_orch.wall_run spawns every clite leg with start_new_session=True, so each leg is a SESSION
# LEADER IN ITS OWN PROCESS GROUP. `kill -- -<queue pgid>` reaches the queue bash + the orchestrator
# python but CANNOT reach a leg; when the orchestrator dies mid-leg the leg is reparented to init and
# keeps streaming tokens from the endpoint until someone kills it by hand (hetero's 2026-11-21 report,
# verbatim shape). So the kill set is built by an INDEPENDENT SIGNATURE SWEEP of the harness's own
# processes: clite legs carry `--config .../cline-homo`, the orchestrator is homo_orch.py, the queue
# is homo_launch08.sh --go. An orphan is in the set by its OWN name, not by its dead parent, so this
# script NEVER early-exits on "no queue running" -- that is precisely the state in which a leg is
# guaranteed to be standing alone. It re-sweeps during verification (a leg spawned mid-stop is still
# caught), escalates TERM->KILL on survivors, and exits NON-ZERO naming every survivor: an operator
# must never have to read a paragraph to learn if the GPU is busy. The VERDICT line is the contract.
#
# What is NEVER in the kill set:
#   * the LM Studio server (:1234) -- shared with hetero and every interactive session; killing it
#     costs a restart and breaks the next launch. Killing the CLIENT stops the in-flight request.
#   * hetero's queue (hetero_overnight/hetero_phase): use hetero/bin/hetero_stop.sh for that.
#   * the operator's own editor session: its clite legs carry --config .../.cline-worker or
#     .cline-planner, never .cline-homo; the sweep anchors on the homo role config dir only. If you
#     override HOMO_CONFIG to a different dir, extend SWEEP_PATTERN below to match it.
set -uo pipefail

HARD=0
case "${1:-}" in
  --hard) HARD=1 ;;
  "") ;;
  *) echo "homo_stop.sh: usage: homo_stop.sh [--hard]" >&2; exit 2 ;;
esac

# The signature sweep. '[--]config' is a character-class trick so the pattern does not start with a
# literal '--' (which pgrep would parse as an option); it still matches every leg's real cmdline.
# CAVEAT, inherent to any pgrep -f sweep: it matches ANY process whose /proc/PID/cmdline contains
# these strings -- including a shell that is merely quoting them (`bash -c '...homo_orch.py...'`).
# An interactive terminal is safe (typed commands live in history, not in cmdline); automation that
# embeds these words in its command line will see itself signalled. That is the documented price of
# catching orphans by their OWN name instead of by a dead parent's process group.
SWEEP_PATTERN='[--]config[^ ]*cline-homo|homo_orch\.py|homo_launch08\.sh --go'
sweep_pids() { pgrep -f "$SWEEP_PATTERN" 2>/dev/null || true; }

# Kill by PROCESS GROUP, re-derived from the live sweep on every call: each target pid resolves to
# its pgid (a session-leader leg has pgid == its own pid), deduplicated, then signalled as a group
# so any tool subprocesses inside it die with it. Groups that vanish between calls are simply not
# re-found -- the next sweep is the source of truth, never a stale list.
kill_groups() { # $1 = TERM|KILL
  local how=$1 p g seen=" "
  for p in $(sweep_pids); do
    g=$(ps -o pg= -p "$p" 2>/dev/null | tr -d ' ')
    [ -n "$g" ] || continue
    case "$seen" in *" $g "*) continue ;; esac
    seen="$seen$g "
    kill -"$how" -- "-$g" 2>/dev/null || true
  done
}

wait_gone() { # $1 = seconds; poll the sweep until empty or timeout. Returns 0 iff gone.
  local deadline=$(( $(date +%s) + $1 ))
  while [ "$(date +%s)" -lt "$deadline" ]; do
    [ -z "$(sweep_pids)" ] && return 0
    sleep 1
  done
  [ -z "$(sweep_pids)" ]
}

BEFORE=$(sweep_pids | tr '\n' ' ')
if [ -n "${BEFORE// /}" ]; then
  echo "homo_stop.sh: signalling ($([ "$HARD" = 1 ] && echo KILL || echo TERM)): $BEFORE"
else
  echo "homo_stop.sh: no homo queue/orchestrator/leg matched -- sweeping anyway (the orphan state is exactly when the sweep matters most)"
fi

if [ "$HARD" = 1 ]; then
  kill_groups KILL
else
  kill_groups TERM
  wait_gone 8 || { echo "homo_stop.sh: survivors after 8s of TERM -- escalating to KILL"; kill_groups KILL; }
fi
wait_gone 3

AFTER=$(sweep_pids)
if [ -n "$AFTER" ]; then
  # Last resort: direct SIGKILL on each survivor pid, then one final look. Only a process that cannot
  # be killed (uninterruptible sleep in a write, zombie held by init) survives this -- and those are
  # named loudly rather than reported as success.
  for p in $AFTER; do kill -9 "$p" 2>/dev/null || true; done
  sleep 1
  AFTER=$(sweep_pids)
fi
if [ -n "$AFTER" ]; then
  echo "homo_stop.sh: VERDICT FAIL -- survivors:" >&2
  printf '%s\n' "$AFTER" | sed 's/^/           /' >&2
  exit 1
fi

rm -f /tmp/homo_launch08.lock   # stale-lock hygiene when the queue was KILLed (its trap cannot run)
echo "homo_stop.sh: VERDICT ok -- no homo queue, orchestrator or clite leg remains"
exit 0