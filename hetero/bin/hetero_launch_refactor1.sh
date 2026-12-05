#!/bin/bash
# hetero_launch_refactor1.sh -- the refactor1 queue: gates first, then the launch.
#
# refactor1 is a REVIEW sprint, not a feature sprint: 5 passes (R1..R5) that collapse
# the 0.5/0.6/0.7 boilerplate and split mega-functions, preserving 100% of external
# behavior. The manifests are PHASE_R*.md. This launcher mirrors hetero_launch07.sh:
# same gates, same clock model, same --cascade/--retry-passes launch. The slate glob
# is PHASE_R*.md; R5 is OPT-IN (see the C slice note) and gated on DECISIONS.md Q5.
#
# Usage (from the repo root):
#   hetero/bin/hetero_launch_refactor1.sh --check        # gates + dry-run, launch nothing
#   hetero/bin/hetero_launch_refactor1.sh --check A      # gates + dry-run of R1..R3
#   hetero/bin/hetero_launch_refactor1.sh --go A         # gates, then launch R1 R2 R3
#   hetero/bin/hetero_launch_refactor1.sh --go B         # gates, then launch R4
#   hetero/bin/hetero_launch_refactor1.sh --go C         # gates, then launch R5 (key dispatch, approved Q5=a)
#   hetero/bin/hetero_launch_refactor1.sh --go D         # gates, then launch R6 (comment sweep, LAST)
#   hetero/bin/hetero_launch_refactor1.sh --go ALL       # one night, all six
#   ... --go A vision                                    # 3rd arg `vision` enables vision-QA (off by default)
# It works from any cwd: the script resolves the repo root from its own location.
# ---------------------------------------------------------------------------
# sh -> bash re-exec guard. MUST stay the first executable statement.
if [ -z "${BASH_VERSION:-}" ]; then
  if [ ! -f "$0" ]; then
    echo "hetero_launch_refactor1.sh: needs bash and cannot find its own file to re-exec (invoked through a pipe?). Run it as ./hetero_launch_refactor1.sh, or bash hetero_launch_refactor1.sh" >&2
    exit 2
  fi
  command -v bash >/dev/null 2>&1 || { echo "hetero_launch_refactor1.sh: needs bash, which is not on PATH" >&2; exit 2; }
  exec bash "$0" "$@"
fi

set -uo pipefail
# REPO ANCHOR: this script lives in hetero/bin, so `cd "$(dirname "$0")"` is not the
# repo root. Every path below is resolved from REPO, so the launcher works from any cwd.
SELF_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO="$(cd "$SELF_DIR/../.." && pwd)"
LIB="$REPO/hetero/lib"
export HETERO_LIB="$LIB"
cd "$REPO" || { echo "[launch-r1] HALT: cannot cd to repo root $REPO"; exit 1; }
export PATH="$HOME/.local/bin:$PATH"
set -a; source "$REPO/hetero/.hetero.env"; set +a

# CTEST_PARALLEL_LEVEL, RECOMPUTED FROM THE BOX, not from the file. The manifests write
# `ctest --test-dir build -E "Bench|Slow"` and `-R "Simulator:"` with NO -j, and ctest with no
# -j runs the cases ONE AT A TIME: measured 23.64 s serial vs 8.15 s parallel on a 32-case group
# (2.9x), and the suite command is 860 cases run the same way inside every gate round. `man
# ctest` says -j defaults to this variable, so setting it parallelizes every ctest the harness
# AND the planner-authored postchecks run, without rewriting 44 manifests.
#
# It is recomputed rather than trusted from the file because hetero_lib.test_jobs() sizes on
# cores AND free RAM, whichever is smaller, and on this box RAM is what binds: the two resident
# models own ~84 GB of 94 GB. A hard-coded 22 is right with the servers idle and wrong with
# them loaded. The file's value is the floor for manual runs that skip this launcher.
_TJ=$(python3 -c 'import sys,os; sys.path.insert(0, os.environ["HETERO_LIB"]);
import hetero_lib as H; print(H.test_jobs())' 2>/dev/null)
if [ -n "${_TJ:-}" ] && [ "$_TJ" -gt 0 ] 2>/dev/null; then
  # Honour an explicit pin BELOW the computed value: an operator who lowered it lowered it for
  # a reason (usually RAM), and the computed value is an upper bound, not an override.
  if [ -n "${CTEST_PARALLEL_LEVEL:-}" ] && [ "$CTEST_PARALLEL_LEVEL" -lt "$_TJ" ] 2>/dev/null; then
    echo "[launch-r1] ctest parallelism: computed -j$_TJ, honouring the lower pin CTEST_PARALLEL_LEVEL=$CTEST_PARALLEL_LEVEL"
  else
    export CTEST_PARALLEL_LEVEL="$_TJ"
    echo "[launch-r1] ctest parallelism: CTEST_PARALLEL_LEVEL=$_TJ (hetero_lib.test_jobs(): cores AND free RAM, whichever is smaller)"
  fi
fi


# THE CLOCK AND THE BUDGET. The refactor1 slate is 6 legs, TIMEOUTs 3,000-5,400
# (R1 5400, R2 3600, R3 3000, R4 5400, R5 5400, R6 5400). Sum of the legs = 28,200 s
# = 7.8 h; 2 passes = 15.7 h. The 0.7-proven ITEM_TIMEOUT=13500 / TOTAL_BUDGET=288000
# are slack-clean for this slate with wide margin (the harness's own funding_warnings()
# model, validated on the 0.7 slate). Do NOT shorten a leg to buy slack -- a short leg
# is a worse round, not a cheaper one (trap 26).
ITEM_TIMEOUT="${ITEM_TIMEOUT:-13500}"
TOTAL_BUDGET="${TOTAL_BUDGET:-288000}"
MODE="${1:---check}"
# The launch arm (see the ARM TOKEN block below) must be settable ONLY by this script's own
# --go path. Unset it here so an inherited HETERO_ARMED=1 in the operator's shell, in
# .hetero.env, or in a harness env file can never arm a sprint by accident.
unset HETERO_ARMED
PHASE="${2:-ALL}"
# VISION-QA is a sprint-end SOFT gate (the 8080 vision model looks at the running app).
# By the operator's call (DECISIONS.md Q6, 2026-12-03) it is OMITTED by default -- it is
# the 300-600s cost, and it is only useful for cosmetic / gameplay-action / visual-state
# verification. Activate it deliberately with the third argument:  ... --go A vision
VISION="${3:-}"

# THE SLATE. Phase A = R1 R2 R3 (the safe wins), phase B = R4 (the mega-function split,
# depends on R1), phase C = R5 (key dispatch, APPROVED Q5=a, run after R1-R4 green), phase
# D = the comment-audit sweep, LAST -- it re-authors comments over the code the other passes
# just amended. The slice is by FILENAME; the harness re-sorts by ORDER (hetero_phase.py), so
# the run order inside each night is right.
#
# THE SLICES MATCH BY FILENAME PATTERN, NOT BY INDEX. They used to be `${ALL_SLATE[@]:5:1}`
# -- a fixed offset -- and splitting PHASE_R6.md into PHASE_R6a..R6f (2026-12-05: the parent
# scope is ~357% of the coder window and killed two legs) silently made D select ONE of the
# six new items and drop the other five. An index slice is a promise about the future shape
# of the directory; a pattern is not. `PHASE_R6*` takes every slice, present and future.
ALL_SLATE=()
for f in .summaries/refactor1/PHASE_R*.md; do
  [ -e "$f" ] && ALL_SLATE+=("$f")
done
if [ ${#ALL_SLATE[@]} -eq 0 ]; then
  echo "[launch-r1] NO refactor1 manifests found (.summaries/refactor1/PHASE_R*.md) -- refusing."
  exit 1
fi
# pick_by_pattern GLOB... -- every slate file whose basename matches any of the patterns.
# SLATE is deliberately NOT local: the caller reads it. `$pat` is deliberately UNQUOTED so
# `case` treats it as a glob; quoting it would make `PHASE_R6*.md` a literal.
pick_by_pattern() {
  local f pat
  for f in "${ALL_SLATE[@]}"; do
    for pat in "$@"; do
      case "${f##*/}" in $pat) SLATE+=("$f"); break ;; esac
    done
  done
}
SLATE=()
case "$PHASE" in
  A)     pick_by_pattern "PHASE_R1.md" "PHASE_R2.md" "PHASE_R3.md" ;;
  B)     pick_by_pattern "PHASE_R4*.md" ;;   # R4 and any future R4a.. split
  C)     pick_by_pattern "PHASE_R5*.md" ;;   # key dispatch, approved Q5=a
  D)     pick_by_pattern "PHASE_R6*.md" ;;   # comment audit, LAST; every slice
  ALL)   SLATE=("${ALL_SLATE[@]}") ;;
  *) echo "[launch-r1] HALT: phase must be A, B, C, D or ALL (got '$PHASE')"; exit 1 ;;
esac
if [ ${#SLATE[@]} -eq 0 ]; then
  echo "[launch-r1] HALT: phase '$PHASE' selected no manifests (slate has ${#ALL_SLATE[@]} files)"
  echo "[launch-r1]        the directory holds: $(basename -a "${ALL_SLATE[@]}" | tr '\n' ' ')"
  exit 1
fi
MANIFESTS=()
for f in "${SLATE[@]}"; do MANIFESTS+=(--manifest "$f"); done
echo "[launch-r1] slate: phase $PHASE, ${#SLATE[@]} items: ${SLATE[*]}"

echo "[launch-r1] gate 0/6  the orchestrator brief resolves (THE 26-SECOND-ITEM KILLER)"
BRIEF_DIR=$(dirname "${SLATE[0]}")
if [ ! -e "$BRIEF_DIR/handoff_prompt.md" ]; then
  echo "[launch-r1] HALT: $BRIEF_DIR/handoff_prompt.md does not resolve."
  echo "           Fix: ln -s ../0.5/handoff_prompt.md $BRIEF_DIR/handoff_prompt.md"
  exit 1
fi
if [ ! -s "$(readlink -f "$BRIEF_DIR/handoff_prompt.md")" ]; then
  echo "[launch-r1] HALT: $BRIEF_DIR/handoff_prompt.md resolves but is EMPTY"; exit 1
fi
echo "           $(readlink -f "$BRIEF_DIR/handoff_prompt.md") ($(wc -c < "$(readlink -f "$BRIEF_DIR/handoff_prompt.md")") B)"

echo "[launch-r1] gate 1/6  re-measure every READ_BUDGET claim from the tree (trap 40)"
python3 "$LIB/hetero_requote.py" "${SLATE[@]}" > /tmp/launch_r1_requote.txt 2>&1
if [ $? -ne 0 ]; then echo "[launch-r1] HALT: READ_BUDGET claims could not be re-measured"; tail -20 /tmp/launch_r1_requote.txt; exit 1; fi
grep -q 're-measured from the tree' /tmp/launch_r1_requote.txt \
  && echo "           claims re-measured (see /tmp/launch_r1_requote.txt)" \
  || echo "           all claims already matched the tree"

echo "[launch-r1] gate 1b/6  close-out: mark prior-sprint LANDED items verify (ends the read-budget rot)"
# An item that landed OUTSIDE the harness's commit path (a manual completion, e.g. 0.7 D8a/D8b)
# never gets mark_verify, so it stays LIVE and its READ_BUDGET claim goes stale as the sprint
# grows the files it quotes -- which BLOCKS the healthcheck (gate 2). Mark every LANDED
# non-verify item in 0.5/0.6/0.7 as DRIVER: verify so its claim leaves the live set. This is the
# "close out the run" step; it is idempotent, and it only marks items whose postchecks are ALL
# green (a red item is left LIVE so it is not closed out early). Commit the manifest edits after.
python3 "$LIB/hetero_replay.py" --part-b --mark --yes > /tmp/launch_r1_mark05.txt 2>&1
M06c=(); for f in .summaries/0.6/PHASE_C*.md; do M06c+=(--manifest "$f"); done
python3 "$LIB/hetero_replay.py" "${M06c[@]}" --mark --yes > /tmp/launch_r1_mark06.txt 2>&1
M07c=(); for f in .summaries/0.7/PHASE_D*.md; do M07c+=(--manifest "$f"); done
python3 "$LIB/hetero_replay.py" "${M07c[@]}" --mark --yes > /tmp/launch_r1_mark07.txt 2>&1
if grep -h 'MARKED' /tmp/launch_r1_mark05.txt /tmp/launch_r1_mark06.txt /tmp/launch_r1_mark07.txt | sed 's/^/           /'; then
  echo "           (commit these manifest edits: every later run costs 0.1s per item, not ~1h)"
else
  echo "           nothing new to mark -- the tree is already closed out"
fi


echo "[launch-r1] gate 2/6  healthcheck"
python3 "$LIB/hetero_healthcheck.py" > /tmp/launch_r1_health.txt 2>&1
if [ $? -ne 0 ]; then echo "[launch-r1] HALT: healthcheck not ALL GREEN"; tail -20 /tmp/launch_r1_health.txt; exit 1; fi
echo "           ALL GREEN"


echo "[launch-r1] gate 3/6  the 0.5/0.6/0.7 slates are still landed (a refactor must not un-land them)"
# refactor1 edits the SAME files the 0.5/0.6/0.7 items landed. A refactor pass that
# breaks a prior sprint's postcheck is a regression, and this gate is the only thing
# that catches it before the night.
#
# KEPT SEQUENTIAL, and the measurement is why. Running the three slates concurrently was
# tried on 2026-12-04 and LOST: 67 s serial became ~90 s, twice, on two independent runs.
# The reason is arithmetic, not scheduling: the three processes must SHARE the runner
# budget (CTEST_PARALLEL_LEVEL is split three ways so the total stays at
# hetero_lib.test_jobs(), because RAM, not cores, binds this box), so concurrency buys no
# extra throughput and pays process-startup and cache-cold costs instead. Concurrency only
# wins if the total runner count is preserved, and on 4 GB free it cannot be. The disk
# memo is what actually helps gate 3: the second and later --check runs reuse the verdicts.
python3 "$LIB/hetero_replay.py" --part-b --verify-rows --expect landed > /tmp/launch_r1_replay05.txt 2>&1
if [ $? -ne 0 ]; then echo "[launch-r1] HALT: a 0.5 verify row is red -- fix the state, never the gate"; tail -20 /tmp/launch_r1_replay05.txt; exit 1; fi
echo "           0.5 Part B rows green"
M06=()
for f in .summaries/0.6/PHASE_C*.md; do [ -e "$f" ] && M06+=(--manifest "$f"); done
python3 "$LIB/hetero_replay.py" "${M06[@]}" --verify-rows --expect landed > /tmp/launch_r1_replay06.txt 2>&1
if [ $? -ne 0 ]; then echo "[launch-r1] HALT: a 0.6 verify row is red -- fix the state, never the gate"; tail -20 /tmp/launch_r1_replay06.txt; exit 1; fi
echo "           0.6 verify rows green"
M07=()
for f in .summaries/0.7/PHASE_D*.md; do [ -e "$f" ] && M07+=(--manifest "$f"); done
python3 "$LIB/hetero_replay.py" "${M07[@]}" --verify-rows --expect landed > /tmp/launch_r1_replay07.txt 2>&1
if [ $? -ne 0 ]; then echo "[launch-r1] HALT: a 0.7 verify row is red -- fix the state, never the gate"; tail -20 /tmp/launch_r1_replay07.txt; exit 1; fi
echo "           0.7 verify rows green"


echo "[launch-r1] gate 4/6  rule-0 honesty control (the audit names the UNBUILT pass)"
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
  python3 "$LIB/hetero_replay.py" "${MANIFESTS[@]}" --item "$UNBUILT" --expect unlanded > /tmp/launch_r1_ctl.txt 2>&1
  if [ $? -ne 0 ]; then echo "[launch-r1] HALT: $UNBUILT reads GREEN -- an unbuilt pass whose checks pass is rule 0 broken"; tail -12 /tmp/launch_r1_ctl.txt; exit 1; fi
  echo "           $UNBUILT (derived from this slate, not hard-coded) reads red as it must"
else
  echo "           no UNBUILT item in the slate -- the control has nothing to control with"
fi

echo "[launch-r1] gate 5/6  funding slack (read this, do not skip it)"
# --no-audit: the dry run's ONLY job here is the funding math, and funding_warnings() is
# computed before the audit and does not depend on it. Without this flag the dry run also
# runs the landed audit (hetero_overnight.py:1108), which replays every item's postchecks --
# measured at 6m44s for this slate, on the SAME six manifests gate 4 audited seconds earlier
# over the SAME tree. That is the same work, twice, and the audit's printout is informational
# in a dry run: gate 4 already printed it. The postcheck memo now makes the repeat nearly
# free, and this flag makes it absent; both are deliberate, because a gate that re-pays
# work it just did is how a 14-minute preflight became normal.
python3 "$LIB/hetero_overnight.py" "${MANIFESTS[@]}" --cascade --retry-passes 1 --no-audit \
    --item-timeout "$ITEM_TIMEOUT" --total-budget "$TOTAL_BUDGET" \
    --dry-run > /tmp/launch_r1_dry.txt 2>&1
grep -E 'WILL RUN WITH NO GATE SLACK|SLACK|WILL NOT RUN' /tmp/launch_r1_dry.txt || echo "           no slack warning"
grep -E '^  [A-Z]' /tmp/launch_r1_dry.txt | head -30
if grep -q 'WILL RUN WITH NO GATE SLACK' /tmp/launch_r1_dry.txt; then
  echo "[launch-r1] HALT: an item is funded with ZERO gate slack. Raise ITEM_TIMEOUT;"
  echo "           never shorten the leg -- a short leg is a worse round, not a cheaper one."
  exit 1
fi

echo "[launch-r1] gate 6/6  scope size: can each item's SCOPE fit the coder's window?"
# 2026-12-04, R6. R6 declared a comment sweep over "the 0.5/0.6/0.7-touched src/*.cpp and
# include/*.hpp". Expanded, that is 106 files / 450,545 tokens = 357% of the 126,241-token
# coder window. It was DISPATCHED, read 142% of room, hit CONTEXT OVERFLOW, and died twice:
# 10,941s lost and 761 insertions / 870 deletions of good work discarded. The harness knew the
# window and knew the scope. It never multiplied them.
#
# `DRIVER: verify` items SKIP: they run no coder leg, so no window can overflow. The first
# version of this gate refused R2, a verify item that PASSED in 29.8s -- a false positive on
# an item that cannot overflow a window it never opens.
#
# HETERO_SCOPE_GATE=off downgrades REFUSE to a warning. It exists so a sprint can proceed on a
# known-impossible item under protest; it is NOT the default, because the default is what
# stopped 10,941s from being spent.
python3 - "${MANIFESTS[@]}" <<'SCOPE_GATE' > /tmp/launch_r1_scope.txt 2>&1
import sys, os
sys.path.insert(0, os.environ.get("HETERO_LIB", "."))
import hetero_lib as H, hetero_sched as S
room = int(os.environ.get("HETERO_CODER_ROOM") or H.CODER_HEADROOM)
repo = os.getcwd()
bad = []
for m in sys.argv[1:]:
    for it in S.parse_manifest_items(m):
        iid = it.get("ITEM")
        if not iid:
            continue
        d = S.scope_size(m, iid, repo, room)
        flag = {"OK": "ok  ", "WARN": "WARN", "REFUSE": "STOP", "SKIP": "skip"}[d["verdict"]]
        print(f"  [{flag}] {iid:5} {d['why']}" + (f"  -> split into {d['split']} items"
              if d["split"] > 1 else ""))
        if d["verdict"] == "REFUSE":
            bad.append(iid)
print(f"\n  room {room:,} tok; working ceiling 60%")
sys.exit(1 if bad else 0)
SCOPE_GATE
SCOPE_RC=$?
grep -vE 'unparsed step0' /tmp/launch_r1_scope.txt | sed 's/^/           /'
if [ "$SCOPE_RC" -ne 0 ]; then
  if [ "${HETERO_SCOPE_GATE:-on}" = "off" ]; then
    echo "[launch-r1] scope gate OFF (HETERO_SCOPE_GATE=off): launching over-sized items anyway."
  else
    echo "[launch-r1] HALT: an item's declared SCOPE cannot fit the coder's window."
    echo "           This is arithmetic, not effort: the round WILL overflow. Split the item into"
    echo "           the number of items printed above (one directory, or one file group, each)."
    echo "           Override with HETERO_SCOPE_GATE=off if you accept the loss."
    exit 1
  fi
fi

if [ "$MODE" != "--go" ]; then
  echo "[launch-r1] --check: gates green, plan above, NOTHING LAUNCHED."
  exit 0
fi

# THE ARM TOKEN. Reaching this line is what arms the launch, and the launch block below
# refuses to run without it. That is a defence against a hazard that fired for real on
# 2026-12-04: this launcher was EDITED while a `--check` run of it was in flight, bash
# tracks its position in a script by BYTE OFFSET, the edit inserted 24 lines above the
# read position, and the running shell resumed mid-token. It then parsed fragments of the
# script as commands (`s: command not found`, `SLACK: command not found`, `WILL: command
# not found`), the `--check` guard above was never evaluated, and a 15.7 h sprint LAUNCHED
# from a command line that said --check. A guard that lives only in the text ahead of the
# launch is not a guard: a corrupted parse skips it. The arm is a variable, set by the
# path that passed the guard and checked by the path that launches, so a parse that jumps
# straight into the launch block finds it empty and halts.
HETERO_ARMED=1

if [ "${HETERO_ARMED:-}" != "1" ]; then
  echo "[launch-r1] HALT: not armed -- HETERO_ARMED is unset, so the --check guard was not"
  echo "           evaluated. A 15.7 h sprint must not launch from a mangled parse."
  exit 1
fi

echo "[launch-r1] LAUNCHING phase $PHASE under systemd-inhibit (this box suspends on idle AC)"
# VISION-QA is OFF by default (operator Q6). It is a sprint-end soft gate that costs
# ~300-600s; activate it deliberately with the third argument `vision`.
VISION_FLAG=()
if [ "$VISION" = "vision" ]; then
  VISION_FLAG=(--qa-vision)
  echo "[launch-r1] VISION-QA ENABLED (deliberate) -- adds ~300-600s at sprint end"
else
  echo "[launch-r1] VISION-QA OFF (default; pass 'vision' as the 3rd arg to enable)"
fi
# PERMANENT RUN LOGS. /tmp/overnight.out is the live tail, but /tmp is cleared on reboot.
# Every launch also writes a durable log under hetero/logs/ (git-ignored) and, at the end,
# a projected-vs-actual line: projected = sum of the slate's leg TIMEOUTs x passes
# (retry-passes + 1); actual = the wall clock the run really took. The authoritative
# per-leg record (verdict, secs, reasons, full-log pointer) is the harness's
# .summaries/refactor1/NIGHT_REPORT.md + PHASE_METRICS.jsonl, written beside the manifests.
LOGDIR="$REPO/hetero/logs"
mkdir -p "$LOGDIR"
PASSES=$(( ${RETRY_PASSES:-1} + 1 ))
PROJECTED=0
for f in "${SLATE[@]}"; do
  t=$(sed -n 's/^TIMEOUT:[[:space:]]*\([0-9]\{1,\}\).*/\1/p' "$f" | head -1)
  [ -n "$t" ] && PROJECTED=$(( PROJECTED + t ))
done
PROJECTED=$(( PROJECTED * PASSES ))
STAMP=$(date -u +%Y%m%d-%H%M%SZ)
LOG="$LOGDIR/refactor1_${PHASE}_${STAMP}.out"
ln -sf "$LOG" /tmp/overnight.out
# `${((...))}` is not bash: this line raised "bad substitution" on every launch (found
# 2026-12-04 while reading the wreckage of a mangled parse). `$((...))` is the arithmetic.
echo "[launch-r1] projected run time: ${PROJECTED}s (~$(( PROJECTED / 3600 ))h$(( (PROJECTED % 3600) / 60 ))m) = slate TIMEOUTs x $PASSES pass(es)"
echo "[launch-r1] permanent log: $LOG  (live tail: /tmp/overnight.out)"
setsid nohup bash -c '
  echo "[run] phase '"$PHASE"' start '"$(date -u +%FT%TZ)"'  projected '"$PROJECTED"'s"
  systemd-inhibit --what=idle:sleep --who=hetero-overnight --why="refactor1 rounds" \
    python3 "'"$LIB"'/hetero_overnight.py" '"${MANIFESTS[*]}"' \
      --cascade --retry-passes '"${RETRY_PASSES:-1}"' \
      --xvfb --item-timeout '"$ITEM_TIMEOUT"' --total-budget '"$TOTAL_BUDGET"' --yes '"${VISION_FLAG[*]}"'
  echo "[run] harness exit $?"
' > "$LOG" 2>&1 < /dev/null &
RUNPID=$!
disown
# The watchdog: when the run's process tree ends, append the projected-vs-actual summary.
setsid nohup bash -c '
  while kill -0 '"$RUNPID"' 2>/dev/null; do sleep 30; done
  start=$(sed -n "s/^\[run\] phase .* start \([^ ]*\) .*/\1/p" "'"$LOG"'" | head -1)
  end=$(date -u +%FT%TZ)
  s=$(date -u -d "$start" +%s 2>/dev/null); e=$(date -u +%s)
  act=$(( e - ${s:-e} ))
  { echo "[summary] phase '"$PHASE"' start $start  end $end  ACTUAL ${act}s  PROJECTED '"$PROJECTED"'s"
    echo "[summary] per-leg verdicts + reasons: '"$REPO"'/.summaries/refactor1/NIGHT_REPORT*.md"
    echo "[summary] per-leg secs (machine): '"$REPO"'/.summaries/refactor1/PHASE_METRICS.jsonl"
  } >> "'"$LOG"'"
' >/dev/null 2>&1 < /dev/null &
disown
sleep 3
echo "[launch-r1] launched phase $PHASE. Permanent log: $LOG  (live tail: /tmp/overnight.out)"
echo "[launch-r1] watch:  tail -f $LOG"
echo "[launch-r1]        python3 $LIB/hetero_overnight.py --status"
echo "[launch-r1] after:  cat $LOGDIR/refactor1_${PHASE}_*.out | grep -E '\[run\]|\[summary\]'"
echo "[launch-r1]        cat .summaries/refactor1/NIGHT_REPORT*.md   (which legs failed + why)"
echo "[launch-r1] stop:  $REPO/hetero/bin/hetero_stop.sh"
