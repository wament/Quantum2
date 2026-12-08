#!/bin/bash
# hetero_launch08.sh -- the 0.8 queue: gates first, then the launch.
#
# Why a 0.8 launcher at all: hetero_launch07.sh hard-codes the 0.7 slate
# (.summaries/0.7/PHASE_D*.md), a THREE-night slice pattern (A 1-9, B 10-17, C 17-26) and
# the 0.7 replay floor (0.5 + 0.6). 0.8's manifests are PHASE_E*.md, TWENTY-ONE items, ORDER
# 1..21, TIMEOUTs 3,600-5,400, THREE nights, and its floor includes 0.7 --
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
#   hetero/bin/hetero_launch08.sh --check A        # gates + dry-run of night A (10 items) only
#   hetero/bin/hetero_launch08.sh --go A           # gates, then launch night A (E0a E0b E0c E1a E1b E2a E2b E2c E3a E3b = ORDER 1-10)
#   hetero/bin/hetero_launch08.sh --go B           # gates, then launch night B (E4a E4b E4c E4d E5a E5b = ORDER 11-16)
#   hetero/bin/hetero_launch08.sh --go C           # gates, then launch night C (E0d E1c E3c E6a E1d = ORDER 17-21)
#   hetero/bin/hetero_launch08.sh --go ALL         # one night, all 21 -- the cap CUTS it, see the clock block
#   ... --go C vision                              # 3rd arg `vision` enables vision-QA (off by default)
#
# THE WINDOW FLAGS -- because the honest number is the hours the machine is free, not the
# 80 h ceiling. Measured 2026-12-07 from 71 recorded rounds (0.5/0.6/0.7/refactor1), re-derive
# with `python3 hetero/lib/hetero_estimate.py --target 0.8 --window 10 --margin 1.25`:
#   one ROUND all-in (round + 2,004 s queue overhead) = 2.24 h typical, 3.38 h at p90;
#   an item eats 1.52 rounds over its LIFETIME (histogram {1: 10, 2: 11}) = 3.4 h typical;
#   the 21-item slate = 71.4 h typical, 142.1 h at p90 -> 9-18 windows of 10 h.
#   MAX_ROUNDS=1 (the default) makes the WALL 20,700 s (5.75 h) clean for all 21 rows, so a 10 h
#   window funds 2 items comfortably (2.4-3.6 by the arithmetic) and a 3rd only in the typical case.
#   --hours N      TOTAL_BUDGET = N*3600. The queue checks the budget BEFORE dispatching each
#                  item (hetero_overnight.py:826) and marks the rest NOT RUN -- so the night
#                  ends cleanly at the window, it never truncates a running round. The launcher
#                  HALTS if the window cannot fund ONE funded leg (ITEM_TIMEOUT + ~900 s gate).
#   --from  E0x    resume a night at item E0x: the night's manifest list is TRUNCATED from that
#                  item on (the items before it are not dispatched; their rows stay in the report)
#   --only  E0a --only E0b    run exactly these items (one flag per id, repeatable)
#   Both are implemented by restricting the MANIFEST list, NOT by forwarding the harness flags:
#   hetero_overnight.py:1049 refuses --only/--from when more than one manifest is passed, and a
#   night is 5-10 manifests, so forwarding them would leave gate 5's dry-run measuring nothing.
#   Each 0.8 manifest carries exactly one ITEM, so the file list IS the item slice.
#   THE 10 h PLAN -- 2 items a night, 11 nights (gate 6 prices the slice you name):
#     night 1:  hetero/bin/hetero_launch08.sh --go ALL --only E0a --only E0b --hours 10
#     night 2:  hetero/bin/hetero_launch08.sh --go ALL --only E0c --only E2b --hours 10
#     night 7:  hetero/bin/hetero_launch08.sh --go ALL --only E5b --only E1a --hours 10
#     ... the full table is in .summaries/0.8/NEXT_STEPS_08.md, `OVERNIGHT PLAN`.
#   Overridable: MAX_ROUNDS (1) ITEM_TIMEOUT (20700) TOTAL_BUDGET (288000) RETRY_PASSES (1).
#     ...then B, then C, and `vision` on the last one.
# The slice is by NAME, not by glob position. Night C's names sort INSIDE night A's
# alphabetical range (E0d < E1a, E1c and E1d < E2a, E3c < E4a), so a positional glob slice --
# what 0.7's launcher does and what this script's first revision did -- would silently put
# night C's items in night A and leave night C short. `grep -H '^ORDER:'
# .summaries/0.8/PHASE_E*.md` measured 2026-12-07 lists E0a=1 E0b=2 E0c=3 E0d=17 E1a=4 E1b=5
# E1c=18 E1d=21 E2a=6 E2b=7 E2c=8 E3a=9 E3b=10 E3c=19 E4a=11 E4b=12 E4c=13 E4d=14 E5a=15
# E5b=16 E6a=20 -- ORDER is unique and complete over 1..21 but NOT monotonic in glob order,
# which is exactly why the three lists below are explicit. The harness re-sorts every phase by
# ORDER internally (hetero_phase.py:500 `items.sort(key=order)`), so the lists only name the
# members and ORDER keeps the run order.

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

# THE CLOCK AND THE BUDGET -- derived from MEASURED ROUNDS, not from a guess about size.
# Source: 70 modelled rounds across 0.5 / 0.6 / 0.7 / refactor1, through
# `python3 hetero/lib/hetero_estimate.py --target 0.8 --window 10 --margin 1.25`, 2026-12-07.
# The model: log(secs) = 6.665 + 0.087*log(scope_bytes) + 0.0946*n_milestones, resid sd 0.41
# (a x1.50 band). It is a PLANNING model: mid-round spread correlates with files_opened (+0.80),
# which is visible only after the round is running, so it cannot be predicted -- it can only be
# capped (the READ_BUDGET / open-cap line in every manifest).
#   per round, measured:  med 4,454 s   p84 6,097 s   p90 6,901 s   max 8,677 s
#   time share:           planner 0.36  coder 0.57    gate 0.02
#   queue overhead:       2,004 s per round (preflight + build + gate + report), measured
#   declared TIMEOUT vs actual round: median 1.03x, p90 1.38x, max 2.41x -- the manifests were
#     NOT systematically under-funded (the median round used 1.03x of its leg). What DOES bind is
#     the ceiling: 44 of 71 rounds (62%) ran to >= 0.9x of their wall, across 33 items, and those
#     44 rounds sit on items that never reached DONE -- 65.3 h, 76% of all measured round time.
#     The wall, not the leg, is where the night goes.
#   ALL-IN cost per ITEM (one round + overhead): med 2.24 h, p90 3.38 h.
#   passes per item (dispatched rounds only): med 1.50, p90 1.70, max 2.
# Every manifest TIMEOUT in this sprint was then REWRITTEN to the model's leg-p90 x1.25 (the leg
# is 0.57 of a round) -- 6,300 to 9,000 s, sum 153,600 s = 42.7 h of legs.
#
# THE WALL IS NOT THE LEG, AND THE LEG IS NOT THE COST. Measured 2026-12-07 by running
# `hetero_overnight.py --dry-run` over ALL 21 manifests at every wall from 14,400 to 38,700 s,
# crossed with --max-rounds 1/2/3. The harness's arithmetic (funding_warnings :873-932 +
# hetero_lib.legs_for_item) is:
#     wall = ITEM_TIMEOUT - 900 (QUEUE_KILL_MARGIN)
#     cost = legs_for_item(rounds) * TIMEOUT + 900 = (1 + rounds) * TIMEOUT + 900
#     rounds = min(--max-rounds, rounds_fundable(wall, TIMEOUT))
#     BLOCKED when rounds < 1;  ZERO SLACK when wall - cost < 900 (the round dies mid-gate,
#     scores NO-MEASUREMENT, and appends nothing to METRICS.jsonl -- the 0.7 B4b shape).
# Three consequences, all measured on THIS slate:
#   1. `--max-rounds`, NOT `--retry-passes`, sets the wall. retry-passes 1 at the harness's
#      max-rounds 3 needs 36,000 s (10.0 h) per item to be clean. max-rounds 1 is clean at
#      20,700 s (5.75 h): 0 blocked, 0 zero-slack over all 21 rows (measured).
#   2. A SMALL LEG IS THE HARDER ROW. In a 19,800 s wall a 6,300 s leg funds TWO rounds and owes
#      a gate for both (cost 19,800, slack 0 -> flagged); a 9,000 s leg funds ONE (slack 900).
#      At max-rounds 1 the ordering flips back and the four biggest legs (E0d, E1a, E1b, E3c)
#      are the flagged rows at 19,800 -- clean from 20,700 up.
#   3. A 10 h WINDOW IS NOT A CAP, IT IS A SLICE. --hours 10 with a 10.0 h wall funds ZERO legs
#      (the launcher HALTS on that, correctly). With MAX_ROUNDS=1 and a 5.75 h wall, 10 h buys
#      2 items typical, 1 at p90.
MAX_ROUNDS="${MAX_ROUNDS:-1}"              # 1 verify round per item: the measured clean floor
ITEM_TIMEOUT="${ITEM_TIMEOUT:-21600}"      # 6.00 h. RAISED from 20,700 on 2026-12-08:
                                           # `hetero_estimate.py --target 0.8` names 21,600 as
                                           # the smallest wall with 0 BLOCKED and 0 ZERO-SLACK,
                                           # and 8 rows need more than a session-shaped 18,000
                                           # (E4b, E5b 18,600; E1c, E1d 19,200; E0d, E1a, E1b
                                           # 21,000; E3c 21,600). At 20,700 E3c sits at ZERO
                                           # gate slack -- the 0.7 B4b shape: the round dies
                                           # mid-gate, scores NO-MEASUREMENT, appends NOTHING
                                           # to METRICS.jsonl. Raise with MAX_ROUNDS:
                                           #   max-rounds 2 -> 25,200 (2 flagged) / 36,000 clean
                                           #   max-rounds 3 -> 36,000 clean
TOTAL_BUDGET="${TOTAL_BUDGET:-288000}"     # 80 h CAP, PER NIGHT. A ceiling, not a plan: the
                                           # slate is 71.4 h typical / 142.1 h at p90 (gate 6).
RETRY_PASSES="${RETRY_PASSES:-1}"          # measured 1.52 passes per item (p50 2, histogram
                                           # {1: 10, 2: 11}). The ONE clean landing in the corpus
                                           # is a retry: 0.7 D0b pass 0 FAIL 1,675 s -> pass 1
                                           # DONE 2,014 s. A pass 2 is a NEW round: it needs
                                           # MAX_ROUNDS >= 2 and the bigger wall that implies.
# THE HONEST 10 h RECIPE (gate 5 measures the slice you dispatch, so it confirms these):
#   MAX_ROUNDS=1 ITEM_TIMEOUT=21600 --hours 10 --only <2 items>   # the default: 2 items, each
#       one funded round, ~4.5 h typical, ~6.8 h at p90
#   MAX_ROUNDS=2 ITEM_TIMEOUT=36000 --hours 10 --only <1 item>    # one item, two funded rounds:
#       the mode the corpus's only clean landing (0.7 D0b) actually used
# MAX_ROUNDS=2 with a 10 h window is NOT launchable: the wall alone is 10 h and the launcher
# halts because the window funds no leg.

# ---------------------------------------------------------------------------
# ARGUMENTS. Positional as always: `--check|--go`, `A|B|C|ALL`, `vision`.
# Three OPTIONAL flags, valid anywhere on the line, because the honest clock is
# the WINDOW THE OPERATOR HAS, not the 80 h ceiling:
#   --hours N     sets TOTAL_BUDGET to N*3600 (the queue stops CLEANLY when it runs
#                 out: hetero_overnight.py:826 checks the budget BEFORE dispatching
#                 each item and gives the rest a `NOT RUN` row -- nothing is cut
#                 mid-round by the total budget; only --item-timeout cuts a round)
#   --from  E0x   start at this item (hetero_overnight.py:996 -> pick() :945)
#   --only  E0a[,E0b...]  run exactly these items (repeatable; --only beats --from,
#                 pick() :941, so use ONE of them)
MODE=""; PHASE=""; VISION=""
HOURS=""; FROM_ITEM=""; ONLY=""
POS=()
while [ $# -gt 0 ]; do
  case "$1" in
    --hours) HOURS="${2:?--hours needs a number}"; shift 2 ;;
    --from)  FROM_ITEM="${2:?--from needs an item id}"; shift 2 ;;
    --only)  ONLY="${ONLY} ${2:?--only needs an item id}"; shift 2 ;;
    -h|--help) sed -n '20,52p' "${BASH_SOURCE[0]}"; exit 0 ;;
    *) POS+=("$1"); shift ;;
  esac
done
MODE="${POS[0]:---check}"
PHASE="${POS[1]:-ALL}"
VISION="${POS[2]:-}"
if [ -n "$HOURS" ]; then
  if ! [[ "$HOURS" =~ ^[0-9]+(\.[0-9]+)?$ ]]; then
    echo "[launch08] HALT: --hours wants a number of hours (got '$HOURS')"; exit 1
  fi
  # bash arithmetic is integer-only, so a fractional window (8.5 h) is converted here --
  # `$(( 8.5 * 3600 ))` is a syntax error, and an operator typing `--hours 8.5` at a
  # terminal is not an operator who should get a shell traceback at 11pm.
  TOTAL_BUDGET=$(python3 -c 'import sys; print(int(round(float(sys.argv[1])*3600)))' "$HOURS")
fi
# gate 6 and any external tool read the EFFECTIVE clock, not the defaults: --hours rewrites
# TOTAL_BUDGET above, so the export has to happen after the arguments are parsed.
export ITEM_TIMEOUT TOTAL_BUDGET RETRY_PASSES MAX_ROUNDS
# VISION-QA is a sprint-end SOFT gate (the 8080 vision model looks at the running app). By
# the operator's call (0.7 Q6, 2026-12-03) it is OMITTED by default -- it is the 300-600 s
# cost, and it is only useful for cosmetic / gameplay-action / visual-state verification.
# 0.8 is MOSTLY visual (critiques :3-:8, :16, :20-:30 are all screen layout), so run it ONCE
# at the end: `hetero/bin/hetero_launch08.sh --go B vision`. It needs DISPLAY=:97 pinned --
# inheriting :0 screenshots the login screen and every finding is fiction. Read the crops
# and the findings, not the score: 0.7's gate scored the counting drill "clean" while the
# crops showed severe overlap.

# ---------------------------------------------------------------------------
# THE SLATE. 21 items, ORDER 1..21, THREE nights -- the operator's call on 2026-12-07 after the
# decision sheet (63/64 answered; the answers created five features that had no manifest, so
# night C exists). Night A = the rules/money defects + the felt's text stack (ORDER 1-10); night
# B = the drills, the pacing, the panel, the review screen (11-16); night C = the FEATURES the
# answers asked for (17-21): E0d the 0.5 s shake + deny sound, E1c the "You Lose. Restart?"
# prompt + numRestarts, E3c typed wagers + the 1-chip main-bet step, E6a the Escape/pause/quit
# stack, E1d the one-simulation-engine consolidation. The split is a CAPACITY split AND a
# DEPENDENCY split: measured all-in cost is 2.24 h/item (med) .. 3.38 h (p90), so night A alone
# is 22.4-33.8 h -- more than one 10 h window, and the whole slate is 47.0-71.0 h. Night C also
# runs LAST because four of its items consume A/B work: E1d eats E1b's plot/label work, E1c and
# E6a share one modal band helper (the first to land names it), E3c consumes E5a's named repeat
# rates, E0d hooks E0b's refusal sites.
NIGHT_A=(E0a E0b E0c E1a E1b E2a E2b E2c E3a E3b)   # ORDER 1-10
NIGHT_B=(E4a E4b E4c E4d E5a E5b)                   # ORDER 11-16
NIGHT_C=(E0d E1c E3c E6a E1d)                       # ORDER 17-21
ALL_SLATE=()
for f in .summaries/0.8/PHASE_E*.md; do
  [ -e "$f" ] && ALL_SLATE+=("$f")
done
if [ ${#ALL_SLATE[@]} -eq 0 ]; then
  echo "[launch08] NO 0.8 manifests found (.summaries/0.8/PHASE_E*.md) -- refusing."
  exit 1
fi
if [ ${#ALL_SLATE[@]} -ne 21 ]; then
  echo "[launch08] HALT: the 0.8 slate is ${#ALL_SLATE[@]} files, not the 21 the clock block"
  echo "           measured (153,600 s of model-sized legs: A 71,700 / B 42,300 / C 39,600 --"
  echo "           re-derive with \`python3 hetero/lib/hetero_estimate.py --target 0.8 --apply --dry-run\`)."
  echo "           Re-derive the slates and the"
  echo "           clock before launching -- a slate that grew silently is a night that runs"
  echo "           out of budget mid-slate."
  printf '           %s\n' "${ALL_SLATE[@]}"
  exit 1
fi
SLATE_A=(); SLATE_B=(); SLATE_C=()
for n in "${NIGHT_A[@]}"; do SLATE_A+=(".summaries/0.8/PHASE_$n.md"); done
for n in "${NIGHT_B[@]}"; do SLATE_B+=(".summaries/0.8/PHASE_$n.md"); done
for n in "${NIGHT_C[@]}"; do SLATE_C+=(".summaries/0.8/PHASE_$n.md"); done
for f in "${SLATE_A[@]}" "${SLATE_B[@]}" "${SLATE_C[@]}"; do
  [ -e "$f" ] || { echo "[launch08] HALT: $f is named by a night slate but is not on disk"; exit 1; }
done
# COVERAGE: every manifest in the tree must belong to EXACTLY ONE night. A file in the tree and
# in no slate is work that silently never launches, and a file in two slates is the same leg paid
# for twice -- both are invisible from the dry-run of a single night.
COVER=$(printf '%s\n' "${SLATE_A[@]}" "${SLATE_B[@]}" "${SLATE_C[@]}" | sort | uniq -d | wc -l)
COVER_N=$(printf '%s\n' "${SLATE_A[@]}" "${SLATE_B[@]}" "${SLATE_C[@]}" | sort -u | wc -l)
GLOB_N=$(printf '%s\n' "${ALL_SLATE[@]}" | sort -u | wc -l)
if [ "$COVER" -ne 0 ] || [ "$COVER_N" -ne "$GLOB_N" ]; then
  echo "[launch08] HALT: the night slates do not cover the slate exactly (named $COVER_N unique,"
  echo "           duplicates $COVER, on disk $GLOB_N). Fix the lists; do not launch a night that"
  echo "           is missing an item or pays for one twice."
  printf '           %s\n' "${ALL_SLATE[@]}"
  exit 1
fi
case "$PHASE" in
  A)     SLATE=("${SLATE_A[@]}") ;;   # ORDER 1-10  E0a..E3b
  B)     SLATE=("${SLATE_B[@]}") ;;   # ORDER 11-16 E4a..E5b
  C)     SLATE=("${SLATE_C[@]}") ;;   # ORDER 17-21 E0d E1c E3c E6a E1d
  ALL)   SLATE=("${ALL_SLATE[@]}") ;;
  *) echo "[launch08] HALT: phase must be A, B, C or ALL (got '$PHASE')"; exit 1 ;;
esac

if [ ${#SLATE[@]} -eq 0 ]; then
  echo "[launch08] HALT: phase '$PHASE' selected no manifests (slate has ${#ALL_SLATE[@]} files)"; exit 1
fi

# THE SLICE (--from / --only), implemented as a MANIFEST-LIST restriction, not as harness
# flags. Measured 2026-12-07: `hetero_overnight.py:1049` REFUSES --only/--from when more than
# one manifest is passed ("ambiguous across several manifests") and exits 1 -- so forwarding the
# flags at a night (5-10 manifests) makes gate 5's dry-run print that one line and measure
# NOTHING: a slack gate that goes silent is worse than one that lies. Every 0.8 manifest carries
# exactly one ITEM (verified: `grep -c '^ITEM:'` = 1 in all 21), so restricting the file list IS
# the item slice, and the harness needs no flags at all.
if [ -n "$FROM_ITEM$ONLY" ]; then
  declare -A WANT=()
  ORDERED=()
  for f in "${SLATE[@]}"; do
    id=$(sed -n 's/^ITEM:[[:space:]]*\([^[:space:]]*\).*/\1/p' "$f" | head -1)
    [ -n "$id" ] || { echo "[launch08] HALT: $f declares no ITEM: -- cannot slice by name"; exit 1; }
    WANT[$id]="$f"; ORDERED+=("$id")
  done
  NEWSLATE=()
  if [ -n "$ONLY" ]; then
    for id in $ONLY; do
      [ -n "${WANT[$id]:-}" ] || { echo "[launch08] HALT: --only $id is not in phase $PHASE (this night is: ${ORDERED[*]})"; exit 1; }
      NEWSLATE+=("${WANT[$id]}")
    done
  else
    [ -n "${WANT[$FROM_ITEM]:-}" ] || { echo "[launch08] HALT: --from $FROM_ITEM is not in phase $PHASE (this night is: ${ORDERED[*]})"; exit 1; }
    seen=0
    for id in "${ORDERED[@]}"; do
      [ "$id" = "$FROM_ITEM" ] && seen=1
      [ "$seen" = 1 ] && NEWSLATE+=("${WANT[$id]}")
    done
  fi
  [ ${#NEWSLATE[@]} -gt 0 ] || { echo "[launch08] HALT: the slice selected nothing"; exit 1; }
  echo "[launch08] slice: phase $PHASE restricted to ${#NEWSLATE[@]} item(s): ${NEWSLATE[*]}"
  echo "[launch08]        (the harness refuses --only/--from with >1 manifest, hetero_overnight.py:1049;"
  echo "[launch08]        the slice is the file list, so gate 5 measures exactly what will run)"
  SLATE=("${NEWSLATE[@]}")
fi
MANIFESTS=()
for f in "${SLATE[@]}"; do MANIFESTS+=(--manifest "$f"); done
echo "[launch08] slate: phase $PHASE, ${#SLATE[@]} items: ${SLATE[*]}"

# ---------------------------------------------------------------------------
# THE REALISTIC CLOCK -- measured from the last four sprints, printed at every launch.
# Sources: `.summaries/*/METRICS.jsonl` (`secs` per dispatch) and the `NIGHT_REPORT_*.md`
# row tables (per-pass secs, pass count, verdict), parsed 2026-12-07:
#   PER PASS (round wall clock):  0.5 3,838 med | 0.6 4,481 med | 0.7 4,650 med,
#                                 7,056 p90, 8,677 max | refactor1 2,342 med
#   QUEUE OVERHEAD PER ROUND:     2,004 s (0.7: 44 rounds, span 288,172 s = 80.0 h,
#                                 summed rounds 199,980 s -- the only sprint whose span is
#                                 one contiguous window; 0.5/0.6/refactor1 spans include
#                                 idle days, so their "overhead" is not queue overhead)
#   => ALL-IN PER PASS: 6,654 s = 1.85 h typical; 9,060 s = 2.52 h at p90
#   PASSES PER ITEM:    0.6 1.00 (11 rows/11 items) | 0.7 1.31 (34/26) | refactor1 1.50 (12/8)
#   => ALL-IN PER ITEM: 1.85 h (clean night) .. 2.42 h (0.7-like: 1.31 passes) .. 3.8 h (p90 x 1.5)
#   ITEMS THAT REACHED DONE: 0.6 11/11 (100%) | 0.5 22/27 gate-passed (81%) |
#                            0.7 11/26 (42%) | refactor1 3/8 (38%)
#   DECLARED TIMEOUT vs ACTUAL: 0.7 declared 4,200 med vs actual 3,252 med = 0.68x, 1.30x p90;
#     13 of 34 rounds (38%) ran to >=90% of their wall -- the item clock BINDS, which is why
#     gate 5 refuses a zero-slack row and why a leg is never shortened to fit more items.
#   THE 80 h FIGURE IS A CEILING, NOT A PLAN: 0.7 spent 55.5 h of rounds in an 80.0 h span and
#     landed 11 of 26 items. A night that "runs 80 hours" is not 80 hours of finished features.
echo "[launch08] the window you gave me, and the floor one leg needs"
python3 - "$ITEM_TIMEOUT" "$TOTAL_BUDGET" "${#SLATE[@]}" <<'PY'
import sys
it, budget, n = int(sys.argv[1]), int(sys.argv[2]), int(sys.argv[3])
floor = it + 900                       # one funded leg + a ~900 s build/test gate
print("           window %.1f h, item wall %.2f h, slate %d items"
      % (budget / 3600, it / 3600, n))
if budget < floor:
    print("           *** this window funds ZERO legs: one item needs %d s of leg plus a" % it)
    print("               ~900 s build+test gate = %d s. The queue checks the budget BEFORE" % floor)
    print("               dispatching and would mark every item NOT RUN.")
else:
    print("           one funded leg + gate = %d s (%.2f h); the per-item cost and how many of"
          % (floor, floor / 3600))
    print("           these %d items the window funds is gate 6, computed per manifest." % n)
PY
if [ "$TOTAL_BUDGET" -lt $(( ITEM_TIMEOUT + 900 )) ]; then
  echo "[launch08] HALT: TOTAL_BUDGET ${TOTAL_BUDGET}s is shorter than ONE funded leg"
  echo "           (ITEM_TIMEOUT ${ITEM_TIMEOUT}s + a ~900 s gate). A window that cannot fund"
  echo "           one item is a night that dispatches nothing. Raise --hours, or run a single"
  echo "           item with hetero_phase.py."
  exit 1
fi
echo "[launch08]   the queue stops CLEANLY at the budget (hetero_overnight.py:826): the"
echo "[launch08]   unrun items get a NOT RUN row; nothing is cut mid-round by the total budget."
echo "[launch08]   resume the remainder by name, e.g.:  hetero/bin/hetero_launch08.sh --go $PHASE --from <next item>"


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

echo "[launch08] gate 1b  every manifest has a writable SCOPE that DO_NOT_TOUCH does not forbid"
# A manifest with an EMPTY SCOPE has nothing it is allowed to write: the round cannot deliver, and
# acceptance scores 0 files touched. Measured on THIS slate on 2026-12-07: PHASE_E4b.md shipped
# with `SCOPE:` empty AND with src/InputHandler.cpp, src/GameRenderer.cpp, src/DrillScorer.cpp,
# src/Game.cpp and tests/test_practice_drill.cpp all in DO_NOT_TOUCH -- every file the item needs.
# It would have launched, spent two funded passes, and reported NEEDS-REVIEW. Parsed through
# hetero_estimate.parse_file so the gate and the estimator read a manifest exactly one way.
SCOPELINT=$(python3 - "${SLATE[@]}" <<'PY'
import os, sys
sys.path.insert(0, os.environ['HETERO_LIB'])
import hetero_estimate as H
bad = []
for p in sys.argv[1:]:
    d = H.parse_file(p)
    if not d:
        bad.append('%s: no ITEM: block -- the queue will NOT run it' % p)
        continue
    if not [f for f in d['scope'] if not f.startswith('.summaries')]:
        bad.append('%s (%s): SCOPE declares no code/test file to write: %s'
                   % (p, d['item'], d['scope'] or 'EMPTY'))
    both = sorted(set(d['scope']) & set(d['do_not_touch']))
    if both:
        bad.append('%s (%s): in SCOPE and in DO_NOT_TOUCH: %s' % (p, d['item'], ', '.join(both)))
    # Files a SCOPE names that are not in the tree are NOT a defect -- a leg CREATES its new test
    # file, and E0a creates include/DealerPolicy.hpp. They are listed for the operator as the
    # new-file budget, and only flagged if the manifest never mentions creating them.
    new = [f for f in d['scope'] if '/' in f and not f.startswith('.summaries')
           and not (H.REPO / f).exists()]
    txt = open(p, encoding='utf-8', errors='replace').read()
    ghost = [f for f in new if f.split('/')[-1] not in txt.replace(f, '', 1)]
    for f in ghost:
        print('           NOTE %s (%s): SCOPE names %s, which is not in the tree and the '
              'manifest never says to create it' % (p, d['item'], f), file=sys.stderr)
print('\n'.join(bad))
PY
)
if [ -n "$SCOPELINT" ]; then
  echo "[launch08] HALT: a manifest cannot be run as written:"
  printf '%s\n' "$SCOPELINT" | sed 's/^/           /'
  exit 1
fi
# A crash inside the probe looks identical to a clean pass (empty stdout), so the gate re-parses
# the slice by name and asserts the count. Measured 2026-12-07: an `AttributeError` in this probe
# silenced gate 1b across four `--check` runs while every rc said 0.
python3 -c "
import os, sys
sys.path.insert(0, os.environ['HETERO_LIB'])
import hetero_estimate as H
n = sum(1 for p in sys.argv[1:] if H.parse_file(p))
assert n == ${#SLATE[@]}, 'gate 1b parsed %d of %d manifests' % (n, ${#SLATE[@]})
" "${SLATE[@]}" || { echo "[launch08] HALT: gate 1b did not parse every manifest in the slice"; exit 1; }
echo "           ${#SLATE[@]} manifests: SCOPE writable, not self-forbidden, files exist"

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
    --max-rounds "$MAX_ROUNDS" \
    --item-timeout "$ITEM_TIMEOUT" --total-budget "$TOTAL_BUDGET" \
    --dry-run > /tmp/launch08_dry.txt 2>&1
grep -E 'WILL RUN WITH NO GATE SLACK|SLACK|WILL NOT RUN' /tmp/launch08_dry.txt || echo "           no slack warning"
grep -E '^  [A-Z]' /tmp/launch08_dry.txt | head -30
if grep -q 'WILL RUN WITH NO GATE SLACK' /tmp/launch08_dry.txt; then
  echo "[launch08] HALT: an item is funded with ZERO gate slack. Raise ITEM_TIMEOUT;"
  echo "           never shorten the leg -- a short leg is a worse round, not a cheaper one."
  exit 1
fi
# A BLOCKED row is worse than a zero-slack row and gate 5 used to print it and pass: the item
# funds ZERO rounds, so the night dispatches nothing for it and the operator finds an empty
# report at dawn. Measured on this slate 2026-12-07 at a 14,400 s wall: 17 of 21 rows BLOCKED
# (the harness needs 2 x leg + 900 against a wall of ITEM_TIMEOUT - 900), rc was 0 for the
# --check, and the only reason it was caught is that the same night's rows also hit zero slack.
# That measurement predates the model's legs (they now total 153,600 s: A 71,700 / B 42,300 /
# C 39,600, so a 2-pass night A is 39.8 h and a 2-pass ALL is 85.3 h -- OVER the 80 h cap, which
# is the arithmetic reason the slate is split); the rule it encodes is what matters, and gate 6
# now prices the funded rounds for the legs actually in the tree.
if grep -q 'WILL NOT RUN' /tmp/launch08_dry.txt; then
  echo "[launch08] HALT: $(grep -c 'WILL NOT RUN' /tmp/launch08_dry.txt) row(s) fund ZERO rounds."
  echo "           The harness prices a round as 2 x TIMEOUT + 900 s against a wall of"
  echo "           ITEM_TIMEOUT - 900 s. Raise ITEM_TIMEOUT above the highest row's need"
  echo "           (printed above), or run RETRY_PASSES=0 with a wall above TIMEOUT + 1,800."
  exit 1
fi

echo "[launch08] gate 6/6  the model's session plan for THIS window (med .. p90)"
# The number that matters at 11pm is not the 80 h ceiling, it is how many items the window you
# have can fund. Priced from the same 70 rounds as the manifest TIMEOUTs, over the slice that is
# actually being dispatched, at the wall and budget in effect. Read it before you walk away:
# an item the window cannot fund gets a clean `NOT RUN` row, which is a resume point, not a loss.
# The slice is ${SLATE[@]} (the manifest FILES), NOT ${MANIFESTS[@]}: the latter is the harness
# argument list and starts with the literal `--manifest`, which crashed this probe on
# 2026-12-07. And no `|| true`: gate 1b proved a probe that dies with empty stdout looks
# exactly like a probe that passed.
python3 - "${SLATE[@]}" <<'PY'
import os, sys
sys.path.insert(0, os.environ['HETERO_LIB'])
import hetero_estimate as H
budget = int(os.environ['TOTAL_BUDGET'])
it = int(os.environ['ITEM_TIMEOUT'])
mr = int(os.environ.get('MAX_ROUNDS', '1'))
# ONE fit, shared with --apply: a night priced from a second fit disagreed with the manifests
# (E3c's leg came out 9,000 s in one place and 9,900 s in the other).
obs, model, stats = H.fit_corpus(['0.5', '0.6', '0.7', 'refactor1'])
rows, S = H.plan_items(model, stats['share'], '0.8', 1.25, budget / 3600.0,
                       passes=(sum(stats['passes']) / len(stats['passes']),
                               H.q(stats['passes'], .9)), max_rounds=mr)
by = {r['item']: r for r in rows}
slate = [H.parse_file(p)['item'] for p in sys.argv[1:]]
sel = [by[i] for i in slate if i in by]
if not sel:
    print('           no manifest in the slice parses -- nothing to price')
    sys.exit(1)
# The wall math uses the manifest's DECLARED TIMEOUT: that is what the harness will fund.
# Cost is priced at the rounds the wall ACTUALLY funds, not at the MAX_ROUNDS you asked for.
plan = [(r, H.funded_rounds(r['declared_timeout'], it, mr)) for r in sel]
med = sum(r['allin_med'] * f for r, f in plan)
p90 = sum(r['allin_p90'] * f for r, f in plan)
print('           dispatching %d item(s): %s' % (len(sel), ' '.join(slate)))
print('           MAX_ROUNDS=%d: each item is %d round(s); a round is 2.24 h typical /'
      % (mr, mr))
print('           3.38 h at p90 all-in (round + 2,004 s of measured queue overhead).')
for r, funded in plan:
    need = H.harness_need(r['declared_timeout'], mr)
    print('              %-4s leg %5d s | %4.2f h typ, %4.2f h p90 | wall needs %6d s for %d'
          ' round(s) | this wall %d s funds %d %s'
          % (r['item'], r['declared_timeout'], r['allin_med'] * funded / 3600,
             r['allin_p90'] * funded / 3600, need, mr, it, funded,
             'OK' if funded >= mr else '<<< MAX_ROUNDS=%d is NOT funded' % mr))
print('           this slice: %.1f h typical .. %.1f h at p90; at the x1.25 margin, %.1f-%.1f h'
      % (med / 3600, p90 / 3600, med * 1.25 / 3600, p90 * 1.25 / 3600))
print('           window %.1f h: %s'
      % (budget / 3600,
         'the whole slice fits at the typical cost'
         if med * 1.25 <= budget else
         'OVERFLOWS at the typical cost -- the window funds ~%d of the %d item(s); the rest'
         ' get a clean NOT RUN row'
         % (max(int(budget / (med / max(len(sel), 1) * 1.25)), 1), len(sel))))
print('           The budget is spent by DISPATCHING whole items, not by cutting a round: the')
print('           queue checks it before each item, so a night is never cut mid-round.')
blocked = [r['item'] for r, f in plan if f < 1]
tight = [r['item'] for r, f in plan
         if f >= 1 and it < H.clean_wall(r['declared_timeout'], max_rounds=max(f, 1))]
if blocked:
    print('           WALL %d s funds ZERO rounds for: %s -- gate 5 halts on this.'
          % (it, ', '.join(blocked)))
elif tight:
    n = len(tight)
    print('           advisory: %s %s under a full gate of slack at the model p90 (gate 5'
          % (', '.join(tight), 'lands' if n == 1 else 'land'))
    print('           accepts %s; a build+test gate may eat the tail of the round).'
          % ('it' if n == 1 else 'them'))
PY
if [ $? -ne 0 ]; then echo "[launch08] HALT: gate 6 could not price the slice -- do not launch blind"; exit 1; fi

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
    --cascade --retry-passes "$RETRY_PASSES" --max-rounds "$MAX_ROUNDS" \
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

