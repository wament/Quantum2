#!/usr/bin/env python3
"""Raise the CODER server's context ceiling (Strata @8989) so Cline Act mode fits in it.

Why this exists
  Cline's system prompt + tool schemas cost 4831 tokens on the FIRST iteration (measured, and
  confirmed in strata-coder-iq1_m.log: "prompt 4831 tokens"). The coder server runs
  --max-context 8192, so only ~3.3k tokens remain for the actual job. The log shows a real
  round climbing 4831 -> 7116 -> 7949 -> 8054 and stopping: 98% of the window, on a task that
  had not read a source file yet. Strata answers HTTP 400 and NEVER truncates, so the next
  token over the wall kills the run.

The recipe (the planner already uses it at 262144, so it is proven on this box)
  --kv int8          half the KV VRAM (int8 codes + fp16 scale per 64 values)
  --kv-resident N    keep N cells of each QSA layer in VRAM, put the whole K/V in pinned RAM,
                     and give the freed VRAM back to expert slots. Minimum N is 20480.
  --max-context N    the new ceiling.

That matters here because GPU1 is already ~94% full (15372/16311 MiB) while 96 GB of DDR5 sits
mostly idle: moving K/V to RAM is what buys context without VRAM you do not have.

This script EDITS THE CONFIG ONLY. It never touches a running server -- restarting drops a
15 GB model load, so it prints the restart command and leaves the timing to you.

Usage
  ./hetero_coder_ctx.py --dry-run                 # show what would change, write nothing
  ./hetero_coder_ctx.py                           # apply 32768 (backs up the json first)
  ./hetero_coder_ctx.py --max-context 65536
  ./hetero_coder_ctx.py --restore                 # put the backup back
"""
from __future__ import annotations

import argparse
import json
import shutil
import sys
from pathlib import Path

CFG = Path("/home/william-ament/Documents/strata/Strata/strata-coder-iq1_m.json")
PLANNER_CFG = Path("/home/william-ament/Documents/strata/Strata/strata-swift-iq3_s.json")
CLINE_BASELINE = 4831


def flag(args_list: list[str], name: str):
    return args_list[args_list.index(name) + 1] if name in args_list else "?"


def set_flags(args_list: list[str], max_context: int, resident: int) -> list[str]:
    """Replace/insert --max-context, --kv int8, --kv-resident, dropping any prior copies."""
    out: list[str] = []
    i = 0
    while i < len(args_list):
        a = args_list[i]
        if a in ("--max-context", "--kv-resident", "--kv"):
            i += 2
            continue
        out.append(a)
        i += 1
    out += ["--max-context", str(max_context), "--kv", "int8", "--kv-resident", str(resident)]
    dup = [a for a in ("--max-context", "--kv", "--kv-resident") if out.count(a) > 1]
    if dup:
        raise SystemExit(f"refusing to write duplicate flags: {dup}")
    return out


def main() -> int:
    ap = argparse.ArgumentParser(description="Raise the coder Strata server's context ceiling.")
    ap.add_argument("--max-context", type=int, default=32768)
    ap.add_argument("--kv-resident", type=int, default=20480,
                    help="cells kept in VRAM; strata requires >= 20480")
    ap.add_argument("--config", default=str(CFG))
    ap.add_argument("--dry-run", action="store_true")
    ap.add_argument("--restore", action="store_true")
    args = ap.parse_args()

    cfg = Path(args.config)
    bak = cfg.with_name(cfg.name + ".pre-hetero.bak")

    if args.restore:
        if not bak.exists():
            print(f"[ctx] no backup at {bak}; nothing to restore")
            return 1
        shutil.copy2(bak, cfg)
        print(f"[ctx] restored {cfg} from {bak}")
        return 0

    if not cfg.exists():
        print(f"[ctx] no such config: {cfg}")
        return 1
    data = json.loads(cfg.read_text(encoding="utf-8"))
    before = list(data.get("args") or [])
    after = set_flags(before, args.max_context, args.kv_resident)

    room = args.max_context - CLINE_BASELINE
    print(f"[ctx] config        : {cfg}")
    print(f"[ctx] --max-context : {flag(before, '--max-context')} -> {args.max_context}")
    print(f"[ctx] task headroom : ~{room} tokens (n_ctx - Cline's {CLINE_BASELINE}-token baseline)")
    print(f"[ctx] KV            : int8, {args.kv_resident} cells resident in VRAM, whole K/V in pinned RAM")
    if args.kv_resident < 20480:
        print("[ctx] WARNING: strata's --kv-resident minimum is 20480")
    if PLANNER_CFG.exists():
        pa = json.loads(PLANNER_CFG.read_text(encoding="utf-8")).get("args") or []
        if "--kv" in pa:
            print(f"[ctx] planner uses  : --kv {flag(pa, '--kv')} --kv-resident {flag(pa, '--kv-resident')} "
                  f"at --max-context {flag(pa, '--max-context')} (same recipe, proven on this box)")

    if args.dry_run:
        print("[ctx] --dry-run: no file written")
        print("[ctx] new args:\n  " + " ".join(after))
        return 0

    if not bak.exists():
        shutil.copy2(cfg, bak)
        print(f"[ctx] backup        : {bak}")
    data["args"] = after
    # The json says port 8080 while the coder is actually reached on 8989 (the launcher's
    # --port wins). Fix the field so the file stops lying about where the coder lives.
    if data.get("port") == 8080:
        data["port"] = 8989
        print("[ctx] port field    : 8080 -> 8989 (matches the --port the server runs with)")
    cfg.write_text(json.dumps(data, indent=1) + "\n", encoding="utf-8")
    print(f"[ctx] wrote {cfg}")
    print(f"""
[ctx] Config updated. Restart the coder server to load the new ceiling:

    pkill -f 'strata --serve.*coder-iq1_m'      # it holds ~15 GB of GPU1
    cd /home/william-ament/Documents/strata/Strata
    .venv/bin/python serve/server.py --engine strata --config {cfg} --port 8989

    # run-coder-iq1_m.sh still says --port 8080 and WOULD COLLIDE with the planner
    # on 8080 -- pass 8989 explicitly. Then confirm and re-run the preflight:
    curl -s localhost:8989/v1/models
    ./hetero_healthcheck.py
""")
    return 0


if __name__ == "__main__":
    sys.exit(main())
