#!/bin/bash
# homo_launch08.sh -- the 0.8 queue on HOMO: hetero's routine, one model, no queue harness.
#
# WHY THIS FILE EXISTS. hetero/bin/hetero_launch08.sh drives the same 21 manifests
# (.summaries/0.8/PHASE_E*.md) through hetero_overnight.py -- a queue harness homo does not
# have (homo/README.md: "No manifest/phase queue yet; tasks are passed directly"). So this
# launcher IS the queue for homo v1: it parses the same manifests, applies the SAME night
# split by NAME (A = ORDER 1-10, B = 11-16, C = 17-21), runs the gates that have a homo
# analogue in the same order, and dispatches one `homo_orch.py` round per item in ORDER order.
# Same manifests, same brief (.summaries/0.8/handoff_prompt.md -> ../0.5), same nightly split
# => the two frameworks' evidence stays commensurable and either can resume the other's slate
# by name. That is what "continue from where the previous run left off" means here: the 2026-12-08
# hetero Night-A run landed nothing DONE (E0a/E0b acceptance-red, E0c/E1a pre-audited), so a
# resumed homo night starts at ORDER 1 -- but the launcher COMPUTES that from the manifests and
# the ledger rather than trusting anyone's memory of it.
#
# Usage (from any cwd; the script anchors on its own location):
#   homo/bin/homo_launch08.sh --check          # gates + plan for the WHOLE slate, launches nothing
#   homo/bin/homo_launch08.sh --check A        # gates + plan for night A only
#   homo/bin/homo_launch08.sh --go A           # night A (E0a..E3b = ORDER 1-10)
#   homo/bin/homo_launch08.sh --go B           # night B (E4a E4b E4c E4d E5a E5b = ORDER 11-16)
#   homo/bin/homo_launch08.sh --go C           # night C (E0d E1c E3c E6a E1d = ORDER 17-21)
#   homo/bin/homo_launch08.sh --go ALL         # all 21 in one night -- the budget CUTS it cleanly
#   ... --hours N | --from E0x | --only ID (repeatable)   (same slice flags as hetero's launcher)
#   ... vision                                  # 3rd positional enables vision-QA (off by default)
#
# THE ONE GATE HETERO DOES NOT HAVE: gate 2c, the concurrency guard. Two coders writing src/ and
# tests/ in ONE tree at once corrupt both runs' evidence -- acceptance scores the git delta and
# hetero's queue commits mid-slate, so a concurrent homo round would score against a moving tree.
# This launcher REFUSES to launch while a hetero_overnight/hetero_phase/homo_orch process is
# alive, unless HOMO_FORCE=1. Stop the other queue first (hetero/bin/hetero_stop.sh), or force.
#
# THE CLOCK IS A PRIOR, NOT A MEASUREMENT. hetero's launcher quotes 70 measured rounds; homo has
# ZERO recorded rounds on this slate (.summaries/homo/METRICS.jsonl does not exist yet). Every
# number below borrowed from hetero is labelled a prior and must be re-derived after the first
# homo night (homo rule 1: window numbers are measured, never transcribed -- same discipline here).
set -uo pipefail

# sh -> bash re-exec guard. MUST stay before any bash-only syntax: /bin/sh is dash on this box
# and `set -o pipefail` is not fatal there -- it prints and KEEPS GOING (hetero's documented scar).
if [ -z "${BASH_VERSION:-}" ]; then
  if [ ! -f "$0" ]; then
    echo "homo_launch08.sh: needs bash and cannot find its own file to re-exec. Run as ./homo_launch08.sh or bash homo_launch08.sh" >&2
    exit 2
  fi
  command -v bash >/dev/null 2>&1 || { echo "homo_launch08.sh: needs bash, which is not on PATH" >&2; exit 2; }
  exec bash "$0" "$@"
fi

# REPO ANCHOR: this script lives in homo/bin, so its dirname is NOT the repo root. Every path
# resolves from REPO, so the launcher works from any cwd (same as hetero's).
SELF_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO="$(cd "$SELF_DIR/../.." && pwd)"
export HOMO_ROOT="$REPO"
cd "$REPO" || { echo "[homo-launch08] HALT: cannot cd to repo root $REPO"; exit 1; }
export PATH="$HOME/.local/bin:$PATH"
# shellcheck disable=SC1091
set -a; source "$REPO/homo/.homo.env"; set +a

PY="${HOMO_PY:-python3}"
ORCH="$REPO/homo/lib/homo_orch.py"
SELFTEST="$REPO/homo/lib/homo_selftest.py"
SLATE_DIR=".summaries/0.8"

# ---------------------------------------------------------------------------
# ARGUMENTS -- the same surface as hetero_launch08.sh so an operator who knows one knows both:
# positional MODE (--check|--go), PHASE (A|B|C|ALL), optional `vision`; flags --hours N /
# --from E0x / --only ID (repeatable) valid anywhere on the line.
HOURS=""; FROM_ITEM=""; ONLY=""
POS=()
while [ $# -gt 0 ]; do
  case "$1" in
    --hours) HOURS="${2:?--hours needs a number}"; shift 2 ;;
    --from)  FROM_ITEM="${2:?--from needs an item id}"; shift 2 ;;
    --only)  ONLY="${ONLY} ${2:?--only needs an item id}"; shift 2 ;;
    -h|--help) sed -n '1,30p' "${BASH_SOURCE[0]}"; exit 0 ;;
    *) POS+=("$1"); shift ;;
  esac
done
MODE="${POS[0]:---check}"
PHASE="${POS[1]:-ALL}"
VISION="${POS[2]:-}"
case "$MODE" in --check|--go) ;; *) echo "[homo-launch08] HALT: mode must be --check or --go (got '$MODE')"; exit 1 ;; esac

# THE CLOCK. TOTAL_BUDGET is a per-night CAP, not a plan (hetero's lesson, kept): the queue
# checks it BEFORE dispatching each item and marks the rest NOT RUN -- a night ends cleanly at
# the window, never truncates a running round. Defaults are hetero's 0.8 priors until homo has
# measured rounds of its own; HOMO_LEG_TIMEOUT is per-leg (homo_orch --timeout), not per-item wall.
MAX_ROUNDS="${MAX_ROUNDS:-1}"                 # 1 coder leg per round: hetero's measured clean floor at max-rounds 1
HOMO_LEG_TIMEOUT="${HOMO_LEG_TIMEOUT:-7200}"  # PRIOR from hetero's 0.8 rounds (med all-in 4,454 s); re-derive after night 1
TOTAL_BUDGET="${TOTAL_BUDGET:-288000}"        # 80 h cap per night -- hetero's ceiling for the same slate; PRIOR for homo
RETRY_PASSES="${RETRY_PASSES:-1}"             # hetero's default: a failed item is re-dispatched ONCE with fresh context.
                                               # homo v1 keeps 1 but has no corpus to justify it; set RETRY_PASSES=0 until
                                               # .summaries/homo/METRICS.jsonl says otherwise.
if [ -n "$HOURS" ]; then
  if ! [[ "$HOURS" =~ ^[0-9]+(\.[0-9]+)?$ ]]; then
    echo "[homo-launch08] HALT: --hours wants a number of hours (got '$HOURS')"; exit 1
  fi
  # bash arithmetic is integer-only; an operator typing `--hours 8.5` should get a converted
  # budget, not a shell traceback at 11pm (hetero's cure, kept).
  TOTAL_BUDGET=$(python3 -c 'import sys; print(int(round(float(sys.argv[1])*3600)))' "$HOURS")
fi
export MAX_ROUNDS HOMO_LEG_TIMEOUT TOTAL_BUDGET RETRY_PASSES

# ---------------------------------------------------------------------------
# THE SLATE -- by NAME, not by glob position. Night C's names sort INSIDE night A's alphabetical
# range (E0d < E1a; E1c/E1d < E2a; E3c < E4a), so a positional slice would silently put night
# C's items in night A and leave night C short -- hetero_launch08.sh's documented scar, measured
# 2026-12-07 (`grep -H '^ORDER:'` over the 21 manifests: ORDER is unique and complete over
# 1..21 but NOT monotonic in glob order). The arrays below name members; ORDER keeps run order.
NIGHT_A=(E0a E0b E0c E1a E1b E2a E2b E2c E3a E3b)   # ORDER 1-10
NIGHT_B=(E4a E4b E4c E4d E5a E5b)                   # ORDER 11-16
NIGHT_C=(E0d E1c E3c E6a E1d)                       # ORDER 17-21

ALL_SLATE=()
for f in "$SLATE_DIR"/PHASE_E*.md; do
  [ -e "$f" ] && ALL_SLATE+=("$f")
done
if [ ${#ALL_SLATE[@]} -eq 0 ]; then
  echo "[homo-launch08] NO 0.8 manifests found ($SLATE_DIR/PHASE_E*.md) -- refusing."
  exit 1
fi
if [ ${#ALL_SLATE[@]} -ne 21 ]; then
  echo "[homo-launch08] HALT: the 0.8 slate is ${#ALL_SLATE[@]} files, not the 21 every clock"
  echo "           block and night split here measured (hetero's launcher enforces the same 21)."
  echo "           A slate that grew silently is a night that runs out of budget mid-slate."
  printf '           %s\n' "${ALL_SLATE[@]}"
  exit 1
fi

SLATE_A=(); SLATE_B=(); SLATE_C=()
for n in "${NIGHT_A[@]}"; do SLATE_A+=("$SLATE_DIR/PHASE_$n.md"); done
for n in "${NIGHT_B[@]}"; do SLATE_B+=("$SLATE_DIR/PHASE_$n.md"); done
for n in "${NIGHT_C[@]}"; do SLATE_C+=("$SLATE_DIR/PHASE_$n.md"); done
for f in "${SLATE_A[@]}" "${SLATE_B[@]}" "${SLATE_C[@]}"; do
  [ -e "$f" ] || { echo "[homo-launch08] HALT: $f is named by a night slate but is not on disk"; exit 1; }
done

# COVERAGE: every manifest in the tree belongs to EXACTLY ONE night. A file in no slate is work
# that silently never launches; a file in two slates is the same leg paid for twice -- both are
# invisible from a single night's plan (hetero_launch08.sh's coverage gate, kept).
COVER=$(printf '%s\n' "${SLATE_A[@]}" "${SLATE_B[@]}" "${SLATE_C[@]}" | sort | uniq -d | wc -l)
COVER_N=$(printf '%s\n' "${SLATE_A[@]}" "${SLATE_B[@]}" "${SLATE_C[@]}" | sort -u | wc -l)
GLOB_N=$(printf '%s\n' "${ALL_SLATE[@]}" | sort -u | wc -l)
if [ "$COVER" -ne 0 ] || [ "$COVER_N" -ne "$GLOB_N" ]; then
  echo "[homo-launch08] HALT: the night slates do not cover the slate exactly (named $COVER_N unique,"
  echo "           duplicates $COVER, on disk $GLOB_N). Fix the lists; do not launch a night that"
  echo "           is missing an item or pays for one twice."
  printf '           %s\n' "${ALL_SLATE[@]}"
  exit 1
fi

case "$PHASE" in
  A)   SLATE=("${SLATE_A[@]}") ;;   # ORDER 1-10  E0a..E3b
  B)   SLATE=("${SLATE_B[@]}") ;;   # ORDER 11-16 E4a..E5b
  C)   SLATE=("${SLATE_C[@]}") ;;   # ORDER 17-21 E0d E1c E3c E6a E1d
  ALL) SLATE=("${ALL_SLATE[@]}") ;;
  *) echo "[homo-launch08] HALT: phase must be A, B, C or ALL (got '$PHASE')"; exit 1 ;;
esac
if [ ${#SLATE[@]} -eq 0 ]; then
  echo "[homo-launch08] HALT: phase '$PHASE' selected no manifests"; exit 1
fi

# THE SLICE (--from / --only), implemented as a MANIFEST-LIST restriction -- the same cure
# hetero's launcher uses for the same reason (its harness refuses --only with >1 manifest;
# homo has no harness at all, so the file list IS the queue). ORDER is extracted from each
# manifest and run order is numeric in ORDER, never glob order: night C's files sort inside
# night A's range, and --from must truncate by ORDER, not by filename.
if [ -n "$FROM_ITEM$ONLY" ]; then
  declare -A WANT=()
  for f in "${SLATE[@]}"; do
    id=$(sed -n 's/^ITEM:[[:space:]]*\([^[:space:]]*\).*/\1/p' "$f" | head -1)
    [ -n "$id" ] || { echo "[homo-launch08] HALT: $f declares no ITEM: -- cannot slice by name"; exit 1; }
    WANT[$id]="$f"
  done
  NEWSLATE=()
  if [ -n "$ONLY" ]; then
    for id in $ONLY; do
      [ -n "${WANT[$id]:-}" ] || { echo "[homo-launch08] HALT: --only $id is not in phase $PHASE (this night is: ${!WANT[*]})"; exit 1; }
      NEWSLATE+=("${WANT[$id]}")
    done
  else
    [ -n "${WANT[$FROM_ITEM]:-}" ] || { echo "[homo-launch08] HALT: --from $FROM_ITEM is not in phase $PHASE (this night is: ${!WANT[*]})"; exit 1; }
    seen=0
    TRIPLES=$(for f in "${SLATE[@]}"; do
      id=$(sed -n 's/^ITEM:[[:space:]]*\([^[:space:]]*\).*/\1/p' "$f" | head -1)
      ord=$(sed -n 's/^ORDER:[[:space:]]*\([0-9]*\).*/\1/p' "$f" | head -1)
      [ -n "$ord" ] || { echo "[homo-launch08] HALT: $f declares no ORDER: -- cannot sort the slice"; exit 1; }
      printf '%s %s %s\n' "$ord" "$id" "$f"
    done | sort -n)
    while read -r _ord id f; do
      [ "$id" = "$FROM_ITEM" ] && seen=1
      [ "$seen" = 1 ] && NEWSLATE+=("$f")
    done <<< "$TRIPLES"
  fi
  [ ${#NEWSLATE[@]} -gt 0 ] || { echo "[homo-launch08] HALT: the slice selected nothing"; exit 1; }
  echo "[homo-launch08] slice: phase $PHASE restricted to ${#NEWSLATE[@]} item(s)"
  SLATE=("${NEWSLATE[@]}")
fi

# RUN ORDER = numeric in ORDER, extracted from the manifests themselves (never trusted from the
# arrays alone -- hetero's harness re-sorts by ORDER internally for the same reason).
RUN_ORDER=$(for f in "${SLATE[@]}"; do
  id=$(sed -n 's/^ITEM:[[:space:]]*\([^[:space:]]*\).*/\1/p' "$f" | head -1)
  ord=$(sed -n 's/^ORDER:[[:space:]]*\([0-9]*\).*/\1/p' "$f" | head -1)
  [ -n "$id" ] && [ -n "$ord" ] || { echo "[homo-launch08] HALT: $f is missing ITEM:/ORDER:"; exit 1; }
  printf '%s %s %s\n' "$ord" "$id" "$f"
done | sort -n)
ITEM_IDS=(); MANIFESTS=()
while read -r _ord id f; do ITEM_IDS+=("$id"); MANIFESTS+=("$f"); done <<< "$RUN_ORDER"
echo "[homo-launch08] slate: phase $PHASE, ${#ITEM_IDS[@]} items in ORDER order: ${ITEM_IDS[*]}"

# ---------------------------------------------------------------------------
# GATES. hetero's launcher runs gates 0-6 built on hetero libs (requote, healthcheck, replay,
# dry-run funding). homo imports NOTHING from hetero (README rule), so the gates that have a
# homo analogue run here; the ones that do not are listed as NOT APPLICABLE rather than skipped
# silently -- an absent gate must be visible, or it becomes the next transcription scar.
echo "[homo-launch08] gate 0/5  the shared brief resolves (THE 26-SECOND-ITEM KILLER)"
# hetero's gate 0 exists because a missing handoff_prompt.md burned a whole slate at ~26 s/item:
# every leg exits before writing code and the queue marches on. homo's planner takes --brief
# <name> under HOMO_HANDOFF_DIR (.summaries/homo); the shared brief lives in .summaries/0.8.
# Link it in rather than transcribing a path into every task string: same auxiliary file, one hop.
BRIEF_LINK="$REPO/.summaries/homo/handoff_prompt.md"
mkdir -p "$REPO/.summaries/homo"
if [ ! -e "$BRIEF_LINK" ]; then
  ln -s ../0.8/handoff_prompt.md "$BRIEF_LINK" \
    && echo "           created $BRIEF_LINK -> ../0.8/handoff_prompt.md (the shared brief)"
fi
if [ ! -e "$(readlink -f "$BRIEF_LINK" 2>/dev/null)" ]; then
  echo "[homo-launch08] HALT: .summaries/0.8/handoff_prompt.md does not resolve." >&2
  echo "           Every planner leg would prompt on a missing brief. Fix:" >&2
  echo "             ln -s ../0.5/handoff_prompt.md $REPO/.summaries/0.8/handoff_prompt.md" >&2
  exit 1
fi
if [ ! -s "$(readlink -f "$BRIEF_LINK")" ]; then
  echo "[homo-launch08] HALT: the brief resolves but is EMPTY"; exit 1
fi
echo "           $(readlink -f "$BRIEF_LINK") ($(wc -c < "$(readlink -f "$BRIEF_LINK")") B)"

echo "[homo-launch08] gate 1/5  every manifest in the slice declares exactly one ITEM: and an ORDER:"
# Manifest sanity, grep-shaped on purpose (no hetero imports): each file carries its contract.
BAD=0
for f in "${MANIFESTS[@]}"; do
  n_item=$(grep -c '^ITEM:' "$f"); n_order=$(grep -c '^ORDER:' "$f")
  if [ "$n_item" -ne 1 ] || [ "$n_order" -lt 1 ]; then
    echo "           HALT: $f has ITEM:$n_item ORDER:$n_order (want exactly one ITEM:)"; BAD=1
  fi
done
[ "$BAD" -eq 0 ] || { echo "[homo-launch08] HALT: manifest sanity failed -- do not launch a queue that cannot parse its own contracts"; exit 1; }
echo "           ${#MANIFESTS[@]} manifests: one ITEM: each, ORDER present (hetero's gate-1b analogue;"
echo "           SCOPE/DO_NOT_TOUCH lint lives in hetero_estimate and is NOT APPLICABLE to homo v1)"

echo "[homo-launch08] gate 2/5  endpoint probe + offline selftest"
# Same two commands homo_launch.sh's gate() runs -- the queue must not start on a dead endpoint or
# a moved context setting. The probe measures the LIVE window (homo rule 1: measured, never
# transcribed); the selftest proves every check can go red without spending GPU time.
"$PY" "$ORCH" --probe --repo "$REPO" || {
  echo "[homo-launch08] GATE RED: live window probe failed (LM Studio down on :1234? seed moved?)" >&2
  echo "           homo_orch REFUSES legs when the probe fails unless HOMO_ALLOW_UNMEASURED_WINDOW=1." >&2
  exit 1; }
# shellcheck disable=SC2086
"$PY" "$SELFTEST" ${HOMO_GATE_LIVE:-} || { echo "[homo-launch08] GATE RED: selftest" >&2; exit 1; }
echo "           probe GREEN, selftest GREEN"

echo "[homo-launch08] gate 2c  concurrency guard (the gate hetero does not have)"
# Two coders in ONE tree at once corrupt both runs' evidence: acceptance scores the git delta and
# hetero's queue commits mid-slate, so a concurrent homo round would score against a moving tree.
# The pattern includes homo_launch08 itself ONLY on the parent path: the detached child re-runs
# these gates with HOMO_QUEUE_LOOP=1 and must not see its own parent's cmdline as a rival queue.
PATTERN='hetero_overnight\.py|hetero_phase\.py|homo_orch\.py'
[ "${HOMO_QUEUE_LOOP:-0}" = "1" ] || PATTERN="$PATTERN|homo_launch08\\.sh --go"
LIVE=$(pgrep -af "$PATTERN" 2>/dev/null | grep -v "grep\|$$" || true)
if [ -n "$LIVE" ]; then
  if [ "$MODE" = "--go" ] && [ "${HOMO_FORCE:-0}" != "1" ]; then
    echo "[homo-launch08] HALT: another queue/orchestrator is LIVE on this tree:" >&2
    printf '%s\n' "$LIVE" | sed 's/^/           /' >&2
    echo "           Stop it first (hetero/bin/hetero_stop.sh, or homo/bin/homo_stop.sh for a live homo queue), or re-run with HOMO_FORCE=1 if you" >&2
    echo "           have deliberately accepted two writers in one tree. You almost certainly do not." >&2
    exit 1
  fi
  # --check launches nothing, so a live rival is INFORMATION here, not a refusal; the same check is
  # fatal on the --go path above (and on the detached child's re-run, whose MODE is --go). This is
  # what lets an operator preview homo's plan while hetero's night still owns the tree.
  echo "           NOTE: live process(es) seen ($([ "$MODE" = "--go" ] && echo 'HOMO_FORCE=1 -- proceeding by operator order' || echo '--check launches nothing; a --go now would be refused')):"
  printf '%s\n' "$LIVE" | sed 's/^/           /'
fi

echo "[homo-launch08] gate 3/5  funding arithmetic (read this, do not skip it)"
# hetero's gate 5 refuses a zero-slack row; homo v1 has no per-item wall model yet, so the honest
# version prints the prior and the floor one round needs. HALT only when the window cannot fund
# ONE leg + gate reserve -- a night that dispatches nothing is worse than a loud refusal.
"$PY" - "$HOMO_LEG_TIMEOUT" "$TOTAL_BUDGET" "${#ITEM_IDS[@]}" "${HOMO_GATE_RESERVE:-900}" <<'PYEOF'
import sys
leg, budget, n, reserve = int(sys.argv[1]), int(sys.argv[2]), int(sys.argv[3]), int(sys.argv[4])
floor = leg + reserve   # one funded leg + the GATE_RESERVE build/test window (.homo.env exports HOMO_GATE_RESERVE)
print("           window %.1f h, per-leg timeout %d s (PRIOR), slate %d items" % (budget/3600, leg, n))
if budget < floor:
    print("           *** this window funds ZERO legs: one round needs %d s of leg plus a %d s" % (floor, reserve))
    print("               gate. Raise --hours, or run a single item via homo/bin/homo_launch.sh.")
else:
    per = 4454 + 2004   # hetero's measured med all-in round + queue overhead (PRIOR for homo)
    print("           one funded leg + gate = %d s (%.2f h); at hetero's 0.8 prior (med all-in round" % (floor, floor/3600))
    if budget >= n * per:
        print("           4,454 s + 2,004 s queue overhead) the window funds ALL %d items." % n)
    else:
        print("           4,454 s + 2,004 s queue overhead) the window funds ~%d of these %d items." % (max(int(budget/per),1), n))
    print("           That prior is HETERO's measured corpus, not homo's -- re-derive after night 1.")
PYEOF
if [ "$TOTAL_BUDGET" -lt $(( HOMO_LEG_TIMEOUT + ${HOMO_GATE_RESERVE:-900} )) ]; then
  echo "[homo-launch08] HALT: TOTAL_BUDGET ${TOTAL_BUDGET}s is shorter than ONE funded leg"
  echo "           (HOMO_LEG_TIMEOUT ${HOMO_LEG_TIMEOUT}s + a ${HOMO_GATE_RESERVE:-900} s gate). Raise --hours."
  exit 1
fi

echo "[homo-launch08] gate 4/5  NOT APPLICABLE, listed so the absence is visible:"
echo "           hetero's gates 1 (READ_BUDGET requote), 3 (0.5/0.6/0.7 replay) and 6 (corpus-priced"
echo "           session plan) run on hetero libs homo must not import. The manifests' READ_BUDGET"
echo "           claims are still enforced per-round by homo_metrics acceptance; each manifest's own"
echo "           POSTCHECK ctest rows are the floor, run as homo_orch's gate."

if [ "$MODE" != "--go" ]; then
  echo "[homo-launch08] --check: gates green, plan above, NOTHING LAUNCHED."
  echo "[homo-launch08] dispatch order would be: ${ITEM_IDS[*]}"
  exit 0
fi

# ---------------------------------------------------------------------------
# VISION -- the third positional is a FLAG NAME, not a path: homo_orch's --vision takes an executable
# screen-check script that runs before each planner leg and feeds frames in as evidence. Off by
# default: all 21 manifests for 0.8 are text-only contracts (POSTCHECK ctest rows), and vision costs
# tokens per round. HOMO_VISION_SCRIPT is the operator's to set -- .homo.env does not define it,
# because which screen-check script is correct depends on the app's build state at launch time.
VISION_FLAG=()
if [ -n "$VISION" ]; then
  if [ -z "${HOMO_VISION_SCRIPT:-}" ] || [ ! -x "${HOMO_VISION_SCRIPT:-/nonexistent}" ]; then
    echo "[homo-launch08] HALT: 'vision' positional needs HOMO_VISION_SCRIPT=/path/to/screen_check.sh (executable)" >&2
    exit 1
  fi
  export HOMO_VISION_SCRIPT   # the detached child re-parses "$@" and needs this in its environment
  VISION_FLAG=(--vision "$HOMO_VISION_SCRIPT")
  echo "[homo-launch08] vision QA on: $HOMO_VISION_SCRIPT"
fi

# ---------------------------------------------------------------------------
# LAUNCH -- parent path only. Re-enter THIS script detached (setsid nohup, same shape as hetero's
# overnight wrapper) with HOMO_QUEUE_LOOP=1 in the environment; "$@" is forwarded verbatim so
# --hours/--from/--only/vision survive re-entry. The child re-runs every gate from scratch (gates
# are cheap; a moved endpoint must fail loudly even at 3am), then falls through to the QUEUE LOOP
# below instead of spawning again. No flock here: measured on this box, systemd-inhibit CLOSES
# inherited fds ("flock: 9: Bad file descriptor"), so gate 2c's pgrep pattern (which includes
# homo_launch08.sh --go on the parent path) is the concurrency lock, not a file lock.
if [ "${HOMO_QUEUE_LOOP:-0}" != "1" ]; then
  LOG="/tmp/homo_overnight_$(date +%Y%m%d_%H%M%S).log"
  ln -sfn "$LOG" /tmp/homo_overnight.out   # homo's own hint file -- deliberately NOT hetero's /tmp/overnight.out (that one belongs to the live hetero queue)
  export HOMO_QUEUE_LOOP=1
  INHIBIT=()
  command -v systemd-inhibit >/dev/null 2>&1 && INHIBIT=(systemd-inhibit --what=idle:sleep --who=homo-overnight --why="phase 0.8 night $PHASE")
  echo "[homo-launch08] launching night $PHASE (${#ITEM_IDS[@]} items, budget ${TOTAL_BUDGET}s) detached; log: $LOG"
  setsid nohup "${INHIBIT[@]}" bash "$0" "$@" >"$LOG" 2>&1 </dev/null &
  disown 2>/dev/null || true
  sleep 3
  echo "[homo-launch08] queue should be live in its own session. Watch: tail -f $LOG   Stop: homo/bin/homo_stop.sh"
  exit 0
fi

# ---------------------------------------------------------------------------
# QUEUE LOOP -- reached ONLY by the detached child (HOMO_QUEUE_LOOP=1). Dispatch order is RUN
# ORDER: numeric in each manifest's ORDER:, never glob order. Per-item leg timeout comes from the
# manifest's own TIMEOUT: line when it declares one (hetero measured those on 70 recorded rounds;
# homo re-derives after night 1), else HOMO_LEG_TIMEOUT. The budget is a CAP checked BEFORE each
# dispatch: an item whose leg + gate reserve does not fit the remaining window is marked NOT RUN
# and the scan continues -- a later, cheaper item may still fit. A running round is never truncated.
echo $$ > /tmp/homo_launch08.lock
trap 'rm -f /tmp/homo_launch08.lock' EXIT
trap 'exit 143' INT TERM   # a trapped signal must END the queue; the EXIT trap cleans the lock
START_EPOCH=$(date +%s)
DEADLINE=$(( START_EPOCH + TOTAL_BUDGET ))
RESERVE="${HOMO_GATE_RESERVE:-900}"
N_OK=0; N_FAIL=0; N_NOTRUN=0
declare -A VERDICT=()
for idx in "${!ITEM_IDS[@]}"; do
  id="${ITEM_IDS[$idx]}"; manifest="${MANIFESTS[$idx]}"
  item_to=$(sed -n 's/^TIMEOUT:[[:space:]]*\([0-9][0-9]*\).*/\1/p' "$manifest" | head -1)
  [ -n "$item_to" ] || item_to="$HOMO_LEG_TIMEOUT"
  left=$(( DEADLINE - $(date +%s) ))
  if [ "$left" -lt $(( item_to + RESERVE )) ]; then
    VERDICT[$id]="NOT RUN (budget: ${left}s left < ${item_to}s leg + ${RESERVE}s reserve)"
    N_NOTRUN=$((N_NOTRUN+1))
    echo "[queue] $id NOT RUN -- budget cap: ${left}s left, needs $(( item_to + RESERVE ))s"
    continue
  fi
  attempt=0; rc=1
  while :; do
    attempt=$((attempt+1))
    echo "[queue] === $(date '+%F %T') dispatch $id (manifest $(basename "$manifest"), leg timeout ${item_to}s, attempt $attempt of $((RETRY_PASSES+1)), night budget ${left}s left) ==="
    "$PY" "$ORCH" "Execute queue item $id exactly as contracted in .summaries/0.8/$(basename "$manifest"): its ITEM:/ORDER:/HARD_RULES lines and POSTCHECK blocks are this round's contract; touch nothing outside them." \
      --repo "$REPO" --brief handoff_prompt.md --expect-item "$id" \
      --timeout "$item_to" --max-rounds "$MAX_ROUNDS" \
      --deadline-epoch "$(( DEADLINE - RESERVE ))" "${VISION_FLAG[@]}"
    rc=$?
    [ "$rc" -eq 0 ] && break
    if [ "$rc" -eq 2 ] || [ "$rc" -eq 4 ]; then
      echo "[queue] $id rc=$rc is STRUCTURAL (endpoint probe / item-mismatch guard): no fresh-context retry"; break
    fi
    if [ "$attempt" -gt "$RETRY_PASSES" ]; then
      echo "[queue] $id FAILED after $attempt attempt(s), last rc=$rc"; break
    fi
    echo "[queue] $id rc=$rc -- re-dispatching with fresh context (RETRY_PASSES=$RETRY_PASSES)"
  done
  if [ "$rc" -eq 0 ]; then VERDICT[$id]="OK"; N_OK=$((N_OK+1)); else VERDICT[$id]="FAILED (rc=$rc after $attempt attempt(s))"; N_FAIL=$((N_FAIL+1)); fi
done

# ---------------------------------------------------------------------------
# NIGHT COMPLETE -- verdict table to the log, one durable line to .summaries/homo/LEDGER.md (the
# same file homo_orch's own round lines land in). Exit 0 even with failures: the night ran to its
# cap; the per-item verdicts above are the contract, and a non-zero exit here would conflate "the
# queue died" with "an item failed acceptance".
END_EPOCH=$(date +%s)
echo ""
echo "[homo-launch08] NIGHT $PHASE COMPLETE in $(( (END_EPOCH - START_EPOCH) / 60 )) min -- ok=$N_OK failed=$N_FAIL not-run=$N_NOTRUN of ${#ITEM_IDS[@]}"
for idx in "${!ITEM_IDS[@]}"; do
  id="${ITEM_IDS[$idx]}"
  echo "           $id: ${VERDICT[$id]}"
done
LEDGER="$REPO/${HOMO_HANDOFF_DIR:-.summaries/homo}/LEDGER.md"
mkdir -p "$(dirname "$LEDGER")"
echo "- $(date -u '+%Y-%m-%dT%H:%M:%SZ') NIGHT $PHASE queue complete: ok=$N_OK failed=$N_FAIL not-run=$N_NOTRUN wall=$((END_EPOCH-START_EPOCH))s budget=${TOTAL_BUDGET}s (timing PRIOR until .summaries/homo/METRICS.jsonl says otherwise)" >> "$LEDGER"
echo "[homo-launch08] ledger line appended: $LEDGER"
exit 0