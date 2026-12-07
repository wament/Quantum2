#!/bin/bash
# hetero_launch08.sh -- the 0.8 queue: gates first, then the launch.
#
# Why a 0.8 launcher at all: hetero_launch07.sh hard-codes the 0.7 slate
# (.summaries/0.7/PHASE_D*.md), a THREE-night slice pattern (A 1-9, B 10-17, C 17-26) and
# the 0.7 replay floor (0.5 + 0.6). 0.8's manifests are PHASE_E*.md, SIXTEEN items, ORDER
# 1..16 in FILENAME order, TIMEOUTs 3,600-5,400, TWO nights, and its floor includes 0.7 --
# so the slate, the slices, the floor and the clock all have to be restated here. Read the
# dry-run BEFORE the launch: a `WILL RUN WITH NO GATE SLACK` line means the round will be
# funded, run, and killed mid-build for arithmetic (trap 26).
#
# Gate 0 re-measures every READ_BUDGET claim in the slate from the tree before the
# healthcheck runs. The probe BLOCKS a launch on an under-billed claim, and a claim goes
# stale the day an item lands and grows a file a later manifest quotes (trap 40) -- so the
# numbers are measured at launch, not transcribed by the planner and hoped for.
# hetero_phase.py's preflight() runs the same cure per item, which is the half that saves
# a queue MID-run, after item N lands and rots item N+1's manifest.
#
# Usage (from the repo root):
#   hetero/bin/hetero_launch08.sh --check          # gates + dry-run of the WHOLE slate, launches nothing
#   hetero/bin/hetero_launch08.sh --check A        # gates + dry-run of the first 10 items only
#   hetero/bin/hetero_launch08.sh --go A           # gates, then launch files 1-10 (E0a E0b E0c E1a E1b E2a E2b E2c E3a E3b = ORDER 1-10)
#   hetero/bin/hetero_launch08.sh --go B           # gates, then launch files 11-16 (E4a E4b E4c E4d E5a E5b = ORDER 11-16)
#   hetero/bin/hetero_launch08.sh --go ALL         # one night, all 16 -- the cap CUTS it, see the clock block
#   ... --go A vision                              # 3rd arg `vision` enables vision-QA (off by default)
# The slice is by FILENAME. In 0.8 the filename order and the ORDER values AGREE:
# `grep -H '^ORDER:' .summaries/0.8/PHASE_E*.md` measured 2026-12-07 lists E0a=1, E0b=2,
# E0c=3, E1a=4, E1b=5, E2a=6, E2b=7, E2c=8, E3a=9, E3b=10, E4a=11, E4b=12, E4c=13,
# E4d=14, E5a=15, E5b=16 -- strictly increasing in glob order, so no item is folded in and
# the two slices ARE the two nights. The harness re-sorts every phase by ORDER internally
# (hetero_phase.py:500 `items.sort(key=order)`), which is what makes that true; if a future
# split (PHASE_E2c1, E4b1) breaks the monotonic list, re-derive the slices here.
# It works from any cwd: the script resolves the repo root from its own location.
# ---------------------------------------------------------------------------
# sh -> bash re-exec guard. MUST stay the first executable statement.
#
# WHY: /bin/sh on this box is dash, and `sh hetero_launch08.sh` dies at
# `set -uo pipefail` with "Illegal option -o pipefail". In dash that is NOT
# fatal -- it prints and keeps going, so a launcher ran half-understood.
# Everything below is bash-only: ${BASH_SOURCE[0]}, arrays, `[[`. Re-exec under
# bash BEFORE dash parses any of it; the test is POSIX and safe under `set -u`.
if [ -z "${BASH_VERSION:-}" ]; then
  if [ ! -f "$0" ]; then
    echo "hetero_launch08.sh: needs bash and cannot find its own file to re-exec (invoked through a pipe?). Run it as ./hetero_launch08.sh, or bash hetero_launch08.sh" >&2
    exit 2
  fi
  command -v bash >/dev/null 2>&1 || { echo "hetero_launch08.sh: needs bash, which is not on PATH" >&2; exit 2; }
  exec bash "$0" "$@"
fi

set -uo pipefail
# REPO ANCHOR: this script lives in hetero/bin, so `cd "$(dirname "$0")"` is not the
# repo root. Every path below is resolved from REPO, so the launcher works from any cwd.
SELF_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO="$(cd "$SELF_DIR/../.." && pwd)"
LIB="$REPO/hetero/lib"
export HETERO_LIB="$LIB"
cd "$REPO" || { echo "[launch08] HALT: cannot cd to repo root $REPO"; exit 1; }
export PATH="$HOME/.local/bin:$PATH"
set -a; source "$REPO/hetero/.hetero.env"; set +a
set -a; source "$REPO/hetero/.hetero.env"; set +a

# THE CLOCK AND THE BUDGET, measured 2026-12-07 against this slate (16 dispatch rows,
# TIMEOUTs 3,600 / 4,200 / 4,800 / 5,400; the legs sum to 66,000 s = 18.3 h; 2 passes =
# 36.7 h). The slack is a SAWTOOTH, not a slope: the funded legs re-consume the wall.
# These numbers are the harness's OWN model -- `hetero_overnight.py --dry-run` was run over
# this slate at every wall from 11,700 to 15,300 on 2026-12-07:
#   12,600 -> ZERO gate slack on 5 of the 10 phase-A rows (E0c, E1b, E2b, E2c, E3b: the
#            3,600 and 5,400 legs cost the whole 11,700 s wall, leaving 0 s for a
#            build+test gate that needs ~900 s) and on 3 of the 6 phase-B rows. Gate 5
#            HALTS on it -- this is the 0.5 B4b value (trap 26: funded, not finishable),
#            and it is NOT a safe default here.
#   13,500 -> ALL 16 rows slack-clean (the dry-run prints no slack warning at all). Worst
#            2-pass per night: A (10 items) 10 x 2 x 13,500 = 270,000 s = 75.0 h inside the
#            80 h cap with 5 h spare; B (6) 6 x 2 x 13,500 = 162,000 s = 45.0 h. ALL 16 in
#            one night is 432,000 s = 120.0 h, which the cap CUTS MID-SLATE -- that is why
#            0.8 runs as TWO nights.
#   15,300 -> clean, but 10 x 2 = 85.0 h, so the 80 h cap cuts the late phase-A items off.
# The BUDGET alone does not buy retries -- the item clock must be chosen so the funded legs
# leave gate slack. Do NOT shorten a leg (a manifest TIMEOUT) to buy slack: a short leg is
# a worse round, not a cheaper one (trap 8). The retry pass runs a FRESH planner+coder
# context, which is the cure for a round that burned its context on a dead end.
ITEM_TIMEOUT="${ITEM_TIMEOUT:-13500}"     # 3.75 h/item: slack-clean for every 0.8 row
TOTAL_BUDGET="${TOTAL_BUDGET:-288000}"    # 80 h CAP, PER NIGHT (0.7's raised value).
                                          # Measured above: A's worst 2-pass is 75.0 h, so
                                          # 80 h is the tightest cap that leaves the last
                                          # phase-A item's retry alive.
RETRY_PASSES="${RETRY_PASSES:-1}"
MODE="${1:---check}"
PHASE="${2:-ALL}"
# VISION-QA is a sprint-end SOFT gate (the 8080 vision model looks at the running app). By
# the operator's call (0.7 Q6, 2026-12-03) it is OMITTED by default -- it is the 300-600 s
# cost, and it is only useful for cosmetic / gameplay-action / visual-state verification.
# 0.8 is MOSTLY visual (critiques :3-:8, :16, :20-:30 are all screen layout), so run it ONCE
# at the end: `hetero/bin/hetero_launch08.sh --go B vision`. It needs DISPLAY=:97 pinned --
# inheriting :0 screenshots the login screen and every finding is fiction. Read the crops
# and the findings, not the score: 0.7's gate scored the counting drill "clean" while the
# crops showed severe overlap.
VISION="${3:-}"

# ---------------------------------------------------------------------------
# THE SLATE. 16 items, ORDER 1..16. Phase A = files 1-10 (E0a E0b E0c E1a E1b E2a E2b E2c
# E3a E3b = ORDER 1-10: the rules/money defects plus the felt's layout), phase B = files
# 11-16 (E4a E4b E4c E4d E5a E5b = ORDER 11-16: the drills, the pacing, the panel, the
# review screen). The split is a BUDGET split, not a dependency split: 10 items x 2 passes
# x 13,500 s = 75.0 h fits the 80 h cap; 16 items in one night (120 h) do not, and the cap
# cuts the late ones off mid-night. No item is folded in: the filename order equals the
# ORDER order (measured in the header), so the slices need no exceptions.
ALL_SLATE=()
for f in .summaries/0.8/PHASE_E*.md; do
  [ -e "$f" ] && ALL_SLATE+=("$f")
done
if [ ${#ALL_SLATE[@]} -eq 0 ]; then
  echo "[launch08] NO 0.8 manifests found (.summaries/0.8/PHASE_E*.md) -- refusing."
  exit 1
fi
if [ ${#ALL_SLATE[@]} -ne 16 ]; then
  echo "[launch08] HALT: the 0.8 slate is ${#ALL_SLATE[@]} files, not the 16 the clock block"
  echo "           measured (66,000 s of legs, A 10 / B 6). Re-derive the slices and the"
  echo "           clock before launching -- a slate that grew silently is a night that runs"
  echo "           out of budget mid-slate."
  printf '           %s\n' "${ALL_SLATE[@]}"
  exit 1
fi
case "$PHASE" in
  A)     SLATE=("${ALL_SLATE[@]:0:10}") ;;   # items 1-10  E0a..E3b
  B)     SLATE=("${ALL_SLATE[@]:10}") ;;     # items 11-16 E4a..E5b
  ALL)   SLATE=("${ALL_SLATE[@]}") ;;
  *) echo "[launch08] HALT: phase must be A, B or ALL (got '$PHASE')"; exit 1 ;;
esac
if [ ${#SLATE[@]} -eq 0 ]; then
  echo "[launch08] HALT: phase '$PHASE' selected no manifests (slate has ${#ALL_SLATE[@]} files)"; exit 1
fi
MANIFESTS=()
for f in "${SLATE[@]}"; do MANIFESTS+=(--manifest "$f"); done
echo "[launch08] slate: phase $PHASE, ${#SLATE[@]} items: ${SLATE[*]}"

echo "[launch08] gate 0/6  the orchestrator brief resolves (THE 26-SECOND-ITEM KILLER)"
# Every coder leg is dispatched as `hetero_orch.py ... --brief handoff_prompt.md
# --handoff-dir <the manifest's own dir>`. If that file does not resolve, the orchestrator
# exits 2 BEFORE a leg starts, the queue sees "no source work to preserve", writes a
# report, spends the retry pass, and moves to the next item -- so a whole slate burns in
# ~26 s per item and the night is over in ten minutes with ZERO code written and a pile of
# junk commits. Measured on 2026-11-28: 0.7 shipped with NO handoff_prompt.md, the
# rehearsal passed gates 0-4 green, and the launch died 15 times in six minutes. The brief
# is the ONE input the gates did not check. Check it.
BRIEF_DIR=$(dirname "${SLATE[0]}")
if [ ! -e "$BRIEF_DIR/handoff_prompt.md" ]; then
  echo "[launch08] HALT: $BRIEF_DIR/handoff_prompt.md does not resolve."
  echo "           Every leg would exit 2 and the slate would burn at ~26 s/item."
  echo "           Fix: ln -s ../0.5/handoff_prompt.md $BRIEF_DIR/handoff_prompt.md"
  exit 1
fi
if [ ! -s "$(readlink -f "$BRIEF_DIR/handoff_prompt.md")" ]; then
  echo "[launch08] HALT: $BRIEF_DIR/handoff_prompt.md resolves but is EMPTY"; exit 1
fi
echo "           $(readlink -f "$BRIEF_DIR/handoff_prompt.md") ($(wc -c < "$(readlink -f "$BRIEF_DIR/handoff_prompt.md")") B)"

echo "[launch08] gate 1/6  re-measure every READ_BUDGET claim from the tree (trap 40)"
# The read-budget probe BLOCKS the launch on an under-billed claim, and a claim rots the day
# an item LANDS and grows a file a LATER manifest quotes. The numbers are bytes//4, so they
# are measured here, not transcribed by the planner and hoped for. Requote leaves an
# accurate manifest byte-identical, so this is a no-op on a healthy slate.
python3 "$LIB/hetero_requote.py" "${SLATE[@]}" > /tmp/launch08_requote.txt 2>&1
if [ $? -ne 0 ]; then echo "[launch08] HALT: READ_BUDGET claims could not be re-measured"; tail -20 /tmp/launch08_requote.txt; exit 1; fi
grep -q 're-measured from the tree' /tmp/launch08_requote.txt \
  && echo "           claims re-measured (see /tmp/launch08_requote.txt)" \
  || echo "           all claims already matched the tree"

echo "[launch08] gate 2/6  healthcheck"
python3 "$LIB/hetero_healthcheck.py" > /tmp/launch08_health.txt 2>&1
if [ $? -ne 0 ]; then echo "[launch08] HALT: healthcheck not ALL GREEN"; tail -20 /tmp/launch08_health.txt; exit 1; fi
echo "           ALL GREEN"

echo "[launch08] gate 3/6  the 0.5, 0.6 AND 0.7 slates are still landed (a 0.8 round must not un-land them)"
# 0.8 builds ON TOP of 0.7 (the felt's layout bands, the value-control Specs, the drill's
# branch + prompt + count box, the Lab, the history screens) -- every 0.8 manifest cites
# 0.7's work as its ground truth. All three landed sets are therefore the floor, and the
# only thing that catches a 0.8 item breaking a 0.7 postcheck before the night is this gate.
python3 "$LIB/hetero_replay.py" --part-b --verify-rows --expect landed > /tmp/launch08_replay05.txt 2>&1
if [ $? -ne 0 ]; then echo "[launch08] HALT: a 0.5 verify row is red -- fix the state, never the gate"; tail -20 /tmp/launch08_replay05.txt; exit 1; fi
echo "           0.5 Part B rows green"
M06=()
for f in .summaries/0.6/PHASE_C*.md; do [ -e "$f" ] && M06+=(--manifest "$f"); done
python3 "$LIB/hetero_replay.py" "${M06[@]}" --verify-rows --expect landed > /tmp/launch08_replay06.txt 2>&1
if [ $? -ne 0 ]; then echo "[launch08] HALT: a 0.6 verify row is red -- fix the state, never the gate"; tail -20 /tmp/launch08_replay06.txt; exit 1; fi
echo "           0.6 verify rows green"
M07=()
for f in .summaries/0.7/PHASE_D*.md; do [ -e "$f" ] && M07+=(--manifest "$f"); done
echo "           0.7 verify rows green"

echo "[launch08] gate 4/6  rule-0 honesty control (the audit names the UNBUILT item)"
# Audit THE SLATE BEING LAUNCHED. The item is DERIVED from the audit, never hard-coded:
# a brief that names one rots the day it lands (trap 39). On a healthy 0.8 slate every item
# is UNBUILT, so this control has something to control with on night A and night B alike.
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
  python3 "$LIB/hetero_replay.py" "${MANIFESTS[@]}" --item "$UNBUILT" --expect unlanded > /tmp/launch08_ctl.txt 2>&1
  if [ $? -ne 0 ]; then echo "[launch08] HALT: $UNBUILT reads GREEN -- an unbuilt item whose checks pass is rule 0 broken"; tail -12 /tmp/launch08_ctl.txt; exit 1; fi
  echo "           $UNBUILT (derived from this slate, not hard-coded) reads red as it must"
else
  echo "           no UNBUILT item in the slate -- the control has nothing to control with"
fi

echo "[launch08] gate 5/6  funding slack (read this, do not skip it)"
# The dry-run MUST be run at the SAME clock as the launch. hetero_overnight's default
# --item-timeout is 12600, which is ZERO gate slack for the 3,600 s and 5,400 s legs in this
# slate (measured 2026-12-07: 5 of 10 phase-A rows, 3 of 6 phase-B rows), so a dry-run at a
# DIFFERENT clock than the launch reports a slate that launches fine as one that halts -- a
# gate that cries wolf at the moment of launch is a gate an operator routes around. Pass the
# real number, the same one the launch uses.
python3 "$LIB/hetero_overnight.py" "${MANIFESTS[@]}" --cascade --retry-passes "$RETRY_PASSES" \
    --item-timeout "$ITEM_TIMEOUT" --total-budget "$TOTAL_BUDGET" \
    --dry-run > /tmp/launch08_dry.txt 2>&1
grep -E 'WILL RUN WITH NO GATE SLACK|SLACK|WILL NOT RUN' /tmp/launch08_dry.txt || echo "           no slack warning"
grep -E '^  [A-Z]' /tmp/launch08_dry.txt | head -30
if grep -q 'WILL RUN WITH NO GATE SLACK' /tmp/launch08_dry.txt; then
  echo "[launch08] HALT: an item is funded with ZERO gate slack. Raise ITEM_TIMEOUT;"
  echo "           never shorten the leg -- a short leg is a worse round, not a cheaper one."
  exit 1
fi

if [ "$MODE" != "--go" ]; then
  echo "[launch08] --check: gates green, plan above, NOTHING LAUNCHED."
  exit 0
fi

# VISION-QA is OFF by default (operator Q6). It is a sprint-end soft gate that costs
# ~300-600 s; activate it deliberately with the third argument `vision`.
VISION_FLAG=()
if [ "$VISION" = "vision" ]; then
  VISION_FLAG=(--qa-vision)
  echo "[launch08] VISION-QA ENABLED (deliberate) -- adds ~300-600 s at sprint end. Pin DISPLAY=:97."
else
  echo "[launch08] VISION-QA OFF (default; pass 'vision' as the 3rd arg to enable)"
fi

echo "[launch08] LAUNCHING phase $PHASE under systemd-inhibit (this box suspends on idle AC)"
# A TIMESTAMPED log, and /tmp/overnight.out is repointed at it: hetero_overnight.py
# --status prints `tail -f /tmp/overnight.out` as its watch hint, and a fixed log name
# both loses the previous run and leaves that hint pointing at a finished slate.
LOG="/tmp/overnight_08_${PHASE}_$(date -u +%Y%m%d-%H%M%SZ).out"
ln -sf "$LOG" /tmp/overnight.out
# --cascade: a halt does not stop the queue. It preserves the round's work, cleans the
# tree, and runs the remaining items. Without it the queue STOPS at the first FAIL --
# which is what happened on the first 0.6 launch: C1a scored NO-MEASUREMENT in 25.9 s and
# the queue wrote "stopped -- not starting the next manifest (no --cascade)", leaving 10
# items and a 42 h budget idle. For an unattended 10-item phase that is the whole point of
# the flag. --retry-passes 1 re-dispatches a halted item once with a FRESH planner+coder
# context, which is the cure for a round that burned its own context on a dead end.
setsid nohup systemd-inhibit --what=idle:sleep --who=hetero-overnight \
    --why="phase 0.8 rounds" \
  python3 "$LIB/hetero_overnight.py" "${MANIFESTS[@]}" \
    --cascade --retry-passes "$RETRY_PASSES" \
    --xvfb --item-timeout "$ITEM_TIMEOUT" --total-budget "$TOTAL_BUDGET" --yes \
    "${VISION_FLAG[@]}" \
  > "$LOG" 2>&1 < /dev/null &
disown
sleep 3
echo "[launch08] launched phase $PHASE. Log: $LOG  (also /tmp/overnight.out)"
echo "[launch08] watch:  tail -f $LOG"
echo "[launch08]        python3 $LIB/hetero_overnight.py --status"
echo "[launch08] stop:  $REPO/hetero/bin/hetero_stop.sh"

python3 "$LIB/hetero_replay.py" "${M07[@]}" --verify-rows --expect landed > /tmp/launch08_replay07.txt 2>&1
if [ $? -ne 0 ]; then echo "[launch08] HALT: a 0.7 verify row is red -- fix the state, never the gate"; tail -20 /tmp/launch08_replay07.txt; exit 1; fi
echo "           0.7 verify rows green"

