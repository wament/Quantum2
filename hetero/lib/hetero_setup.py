#!/usr/bin/env python3
"""Populate the two per-role Cline provider configs for the heterogeneous orchestrator.

  Planner role -> Strata on GPU0 (localhost:8080), swift-1.5-iq3_s, 262144 ctx, VISION
  Coder  role  -> Strata on GPU1 (localhost:8787), qwen3.8-flash-next-coder-iq1_m, text only

Behaviour
  * If a server's /models listing is reachable, its exact served id is used; otherwise the
    seeded best-guess for that role is written and clearly flagged so you re-run once the
    model is up (the setup script self-heals on every subsequent run).
  * Writes ~/.cline-planner/state/settings/providers.json and
    ~/.cline-worker/state/settings/providers.json -- the layout `--data-dir <role>/state`
    + `--config <role>/state/settings` actually reads.
  * Syncs resolved ids AND provider keys into .hetero.env so `-m`/`-P` never drift.

Usage
  ./hetero_setup.py                                  # resolve live ids; seed if a server is down
  CLINE_BIN=/usr/local/bin/clite ./hetero_setup.py   # point at a non-default clite
"""
from __future__ import annotations

import os
import sys
from pathlib import Path

import hetero_lib as H

HERE = Path(__file__).resolve().parent          # hetero/lib
ENV_PATH = str(HERE.parents[1] / "hetero" / ".hetero.env")   # the env moved with the harness


def _probe(url: str, seed: str):
    try:
        _, ids = H.fetch_models(url)
        return H.choose_model_id(ids, seed), "live"
    except Exception as exc:  # noqa: BLE001
        print(f"      ! {url} not reachable ({exc}); using seeded id")
        return seed, "seeded"


def main() -> int:
    cline = H.bootstrap_path()
    ver = H.cline_version(cline)
    if cline is None:
        print("[setup] WARNING: Cline CLI binary (clite/cline) not located.")
        print("        Install it with:")
        print("          npm i -g @cline/cli --allow-scripts=@cline/cli   # provides the 'clite' command")
        print("        (with --prefix=~/.local it lands in ~/.local/bin, which must be on PATH)")
        print("        or set CLINE_BIN=/path/to/clite before running this script.\n")
    else:
        print(f"[setup] cline found at {cline}  version={ver}\n")

    p_id, p_src = _probe(H.PLANNER_URL, H.SEED_PLANNER_ID)
    w_id, w_src = _probe(H.CODER_URL, H.SEED_WORKER_ID)

    H.write_role_config(H.PLANNER_DIR, H.PLANNER_KEY, H.PLANNER_URL, p_id)
    H.write_role_config(H.CODER_DIR, H.CODER_KEY, H.CODER_URL, w_id)

    changed, ensured = H.refresh_env(ENV_PATH, p_id, w_id)
    if not changed:
        print(f"[setup] {ENV_PATH} already current\n")

    print("[setup] role configs written:")
    print(f"  Planner : {H.PLANNER_DIR}/state/settings/providers.json  -P {H.PLANNER_KEY}  -m {p_id}  [{p_src}]")
    print(f"  Coder   : {H.CODER_DIR}/state/settings/providers.json    -P {H.CODER_KEY}  -m {w_id}  [{w_src}]")

    # Context budget: Cline's system prompt is ~4.8k tokens and strata NEVER truncates an
    # over-long request (HTTP 400), so n_ctx is a hard wall, not a soft limit.
    print()
    for label, url, mid in (("Planner", H.PLANNER_URL, p_id), ("Coder", H.CODER_URL, w_id)):
        n_ctx, room, ok, note = H.context_headroom(url, mid)
        print(f"[context] {label:<8} n_ctx={n_ctx}  {'OK' if ok else 'TOO SMALL'} -- {note}")

    if p_src == "seeded" or w_src == "seeded":
        print("\n[setup] ONE OR MORE MODELS WERE DOWN. Re-run after starting both Strata servers so ids resolve live.")

    print(f"""
[setup] Ready to run (after both servers are up and this script has resolved live ids):
    set -a; source {ENV_PATH}; set +a
    ./hetero_healthcheck.py && ./hetero_orch.py "<your task>" --repo . \\
        --verify --check-cmd "cmake -B build -S . && cmake --build build -j{H.build_jobs()} && ctest --test-dir build -j{H.test_jobs()} --output-on-failure"
""")
    return 0


if __name__ == "__main__":
    sys.exit(main())
