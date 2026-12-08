#!/bin/bash
# homo_launch.sh -- gate, then the round. Naming mirrors hetero/bin/hetero_launch08.sh;
# the gate is the same idea (prove the endpoint and every check can go red BEFORE spending
# GPU time), slimmed for v1's single-endpoint design.
#
#   homo/bin/homo_launch.sh --check [--live]     # probe + selftest, launch nothing
#   homo/bin/homo_launch.sh --go "<task>" [orch args...]
set -euo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"   # .../Quantum2/homo
ROOT="$(dirname "$HERE")"                                  # .../Quantum2 (repo root)
source "$HERE/.homo.env"
export HOMO_ROOT="$ROOT"

PY="${HOMO_PY:-python3}"
ORCH="$HERE/lib/homo_orch.py"
SELFTEST="$HERE/lib/homo_selftest.py"

gate() {
  local live_flag="${1:-}"
  echo "[homo-launch] gate: endpoint probe + selftest ${live_flag:+(LIVE)}"
  "$PY" "$ORCH" --probe --repo "$ROOT" || {
    echo "[homo-launch] GATE RED: live window probe failed (endpoint down? seed moved?)" >&2
    return 1; }
  # shellcheck disable=SC2086
  "$PY" "$SELFTEST" $live_flag || { echo "[homo-launch] GATE RED: selftest" >&2; return 1; }
  echo "[homo-launch] gate GREEN"
}

mode="${1:---check}"
case "$mode" in
  --check)
    shift || true
    live=""
    [[ "${1:-}" == "--live" ]] && { live="--live"; shift || true; }
    gate "$live"
    echo "[homo-launch] check mode: nothing launched."
    ;;
  --go)
    shift
    task="${1:-}"; [[ $# -gt 0 ]] && shift || true
    [[ -n "$task" ]] || { echo "usage: homo_launch.sh --go \"<task>\" [orch args...]" >&2; exit 2; }
    gate "${HOMO_GATE_LIVE:-}"
    cd "$ROOT"
    exec "$PY" "$ORCH" "$task" "$@"
    ;;
  *)
    echo "usage: homo_launch.sh --check [--live] | --go \"<task>\" [orch args...]" >&2
    exit 2
    ;;
esac