#!/usr/bin/env python3
"""Raise / tune the CODER server's context ceiling (Strata @8989) for Cline Act mode.

Where this landed (2026-11-15, all measured on this box)
  Cline's system prompt + tool schemas cost 4831 tokens on the FIRST iteration, before any
  task content -- visible in strata-coder-iq1_m.log as "prompt 4831 tokens". Strata answers
  HTTP 400 and NEVER truncates, so n_ctx is a hard wall, not a soft limit.

  The coder shipped at --max-context 8192, leaving ~3.3k tokens for the entire job. A real
  round climbed 4831 -> 7116 -> 7949 -> 8054 (98% of the window) and died having written no
  files. It was raised to 32768, then to the current 65536, which leaves ~60.7k usable.

The KV recipe that makes 65536 fit on a 16 GiB card that is already ~95% full
  --kv q4_0            4-bit K/V after a Hadamard rotation: HALF of int8's memory
  --kv-resident N      keep N cells of each QSA layer in VRAM, put the whole K/V in pinned
                       RAM, and give the freed VRAM back to expert slots (min 20480)
  --max-context N      the ceiling

  History: fp16 (default) -> int8 at 32768 -> q4_0 at 65536. The planner uses int8 +
  --kv-resident 32768 at 262144. With 96 GB of DDR5, moving K/V to RAM is how you buy
  context on a GPU that has none left.

This script EDITS THE CONFIG ONLY. It never touches a running server -- restarting drops a
15 GB model load, so it prints the restart command and leaves the timing to you.

Usage
  ./hetero_coder_ctx.py --dry-run                 # show what would change, write nothing
  ./hetero_coder_ctx.py                           # apply 65536 / q4_0 / 32768 (backs up json)
  ./hetero_coder_ctx.py --max-context 131072 --kv k8v4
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


def set_flags(args_list: list[str], max_context: int, kv: str, resident: int) -> list[str]:
    """Replace/insert --max-context, --kv <mode>, --kv-resident, dropping any prior copies."""
    out: list[str] = []
    i = 0
    while i < len(args_list):
        a = args_list[i]
        if a in ("--max-context", "--kv-resident", "--kv"):
            i += 2
            continue
        out.append(a)
        i += 1
    out += ["--max-context", str(max_context), "--kv", kv, "--kv-resident", str(resident)]
    dup = [a for a in ("--max-context", "--kv", "--kv-resident") if out.count(a) > 1]
    if dup:
        raise SystemExit(f"refusing to write duplicate flags: {dup}")
    return out


def main() -> int:
    ap = argparse.ArgumentParser(description="Raise the coder Strata server's context ceiling.")
    ap.add_argument("--max-context", type=int, default=65536)
    ap.add_argument("--kv", default="q4_0", choices=["fp16", "int8", "q4_0", "k8v4"],
                    help="KV storage: q4_0 is half of int8's memory (Hadamard-rotated 4-bit); "
                         "this box runs q4_0 to fit 65536 on a 16 GiB card")
    ap.add_argument("--kv-resident", type=int, default=32768,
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
    after = set_flags(before, args.max_context, args.kv, args.kv_resident)

    room = args.max_context - CLINE_BASELINE
    print(f"[ctx] config        : {cfg}")
    print(f"[ctx] --max-context : {flag(before, '--max-context')} -> {args.max_context}")
    print(f"[ctx] task headroom : ~{room} tokens (n_ctx - Cline's {CLINE_BASELINE}-token baseline)")
    print(f"[ctx] KV            : {args.kv}, {args.kv_resident} cells resident in VRAM, whole K/V in pinned RAM")
    if args.kv_resident < 20480:
        print("[ctx] WARNING: strata's --kv-resident minimum is 20480")
    if args.max_context > 65536 and args.kv in ("fp16", "int8"):
        print(f"[ctx] WARNING: --kv {args.kv} at {args.max_context} will likely not fit on a "
              f"16 GiB card that is already ~95% full; q4_0 is what makes 65536 fit here")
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
