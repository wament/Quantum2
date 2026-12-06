#!/usr/bin/env python3
"""Raise / tune the CODER server's context ceiling (Strata @8787) for Cline Act mode.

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
import os
import shutil
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import hetero_lib as H          # CODER_URL is the single source of truth for the coder port

CFG = Path(os.environ.get("HETERO_CODER_CFG",
                          "/home/william-ament/Documents/strata/Strata/strata-coder-iq1_m.json"))
PLANNER_CFG = Path(os.environ.get("HETERO_PLANNER_CFG",
                                  "/home/william-ament/Documents/strata/Strata/strata-swift-iq3_s.json"))
CLINE_BASELINE = 4831


def flag(args_list: list[str], name: str):
    return args_list[args_list.index(name) + 1] if name in args_list else "?"


def set_flags(args_list: list[str], max_context: int, kv: str, resident: int,
              ctx_flag: str = "--max-context", resident_ok: bool = True) -> list[str]:
    """Replace/insert the context ceiling, --kv <mode> and --kv-resident, dropping prior copies.

    A Qwen4 .strata config passes ctx_flag='--max-ctx' and resident_ok=False: strata-q4-lite
    takes --max-ctx and --kv from its own short table and EXITS 2 on --kv-resident, which it
    does not have (it sizes K/V elastically on the card). Writing the Flash-Next spelling into
    a Qwen4 config is a start that dies in the engine."""
    names = [ctx_flag, "--kv"] + (["--kv-resident"] if resident_ok else [])
    # Drop every old spelling of the context ceiling (the Flash-Next --max-context AND Qwen4's
    # --max-ctx), --kv and --kv-resident, then append the canonical tail once. The old code
    # appended unconditionally, which is why the duplicate guard exists: keep exactly one of each.
    out: list[str] = []
    i = 0
    while i < len(args_list):
        a = args_list[i]
        if a in ("--max-context", "--max-ctx", "--kv-resident", "--kv"):
            i += 2
            continue
        out.append(a)
        i += 1
    out += [ctx_flag, str(max_context), "--kv", kv]
    if resident_ok:
        out += ["--kv-resident", str(resident)]
    dup = [a for a in names if out.count(a) > 1]
    if dup:
        raise SystemExit(f"refusing to write duplicate flags: {dup}")
    return out


def set_keys(data: dict, reasoning_budget: int, fit_max: bool, close_retry: bool) -> list[str]:
    """Top-level strata-<model>.json keys that keep a coder leg from dying silent.

    All three are opt-in strata features (serve/runconfig.py registers them; docs/DETAILS.md
    documents them), and all three target the exact shape of the first A1 round, which read
    863,170 tokens, wrote 5,784, touched nothing, and whose last leg spent all 2,564 tokens
    of its remaining room THINKING and answered nothing (`length, cancel=False`):

      reasoning_budget_tokens  caps the thinking. At the cap strata ends it with a wrap-up
                               and `</think>` and the model ANSWERS from there, continuing
                               from what the engine already holds -- nothing is re-read.
                               This is the fix for "thought itself out of the window".
      fit_max_tokens           shortens max_tokens to the room left instead of refusing the
                               request 400 when prompt + max_tokens runs past the context.
      reasoning_close_retry    recovers a reply that ends inside its thinking with no answer
                               and no tool call: closes the thinking once and continues.

    A cap of 1024 was the first fix, and it is tight. The 2026-11-22 B4b round: the coder's
    last patches landed at fuzz factor 1000 and left two compile errors -- `settled` undeclared
    at Simulator.cpp:245/271, and a std::sort over a const vector at :149 -- a leg that runs
    out of thinking mid-plan answers from the truncation. The operator's rule, recorded here so
    the next window does not re-litigate it: the coder should NOT think long, because TASK.md
    already carries the goal, the scope, the milestones and the acceptance -- but a cap that
    cuts the thinking short is worse than one a little longer. 2048 doubles the room and is
    still 1.6% of the 131,072-token window. Reasoning stays on the 262k planner.
    """
    applied: list[str] = []
    if reasoning_budget > 0:
        data["reasoning_budget_tokens"] = reasoning_budget
        applied.append(f"reasoning_budget_tokens={reasoning_budget}")
    else:
        data.pop("reasoning_budget_tokens", None)
        applied.append("reasoning_budget_tokens removed (no cap: the default that killed A1)")
    for key, want in (("fit_max_tokens", fit_max), ("reasoning_close_retry", close_retry)):
        if want:
            data[key] = True
            applied.append(f"{key}=true")
        else:
            data.pop(key, None)
            applied.append(f"{key} removed (strata default)")
    return applied


def main() -> int:
    ap = argparse.ArgumentParser(description="Raise the coder Strata server's context ceiling.")
    ap.add_argument("--max-context", type=int, default=None,
                    help="the ceiling to write. DEFAULT: keep whatever the config already has. "
                         "A hard-coded default is a footgun: the live config is at 131072, so a "
                         "default of 65536 would silently LOWER a server that was raised on "
                         "purpose")
    ap.add_argument("--kv", default=None, choices=["fp16", "int8", "q4_0", "k8v4"],
                    help="KV storage: q4_0 is half of int8's memory (Hadamard-rotated 4-bit). "
                         "DEFAULT: keep the config's current mode")
    ap.add_argument("--kv-resident", type=int, default=None,
                    help="cells kept in VRAM; strata requires >= 20480. DEFAULT: keep current")
    ap.add_argument("--reasoning-budget", type=int, default=2048,
                    help="cap the coder's thinking per request (0 = no cap). The first A1 round "
                         "spent its last 2,564 tokens thinking and answered nothing; strata ends "
                         "the thinking at the cap and makes the model answer. Raised 1024 -> 2048 "
                         "on 2026-11-22: at 1024 the cap cut a B4b coder mid-plan and the leg "
                         "shipped two compile errors")
    ap.add_argument("--fit-max-tokens", dest="fit_max_tokens", action="store_true", default=True,
                    help="shorten max_tokens to the room left instead of refusing 400 at the wall")
    ap.add_argument("--no-fit-max-tokens", dest="fit_max_tokens", action="store_false")
    ap.add_argument("--close-retry", dest="close_retry", action="store_true", default=True,
                    help="recover a reply that ends inside its thinking with no answer")
    ap.add_argument("--no-close-retry", dest="close_retry", action="store_false")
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

    def keep(requested, name, fallback):
        """Resolve a flag: the request wins, else the config's current value, else the recipe."""
        if requested is not None:
            return requested, False
        cur = flag(before, name)
        if isinstance(cur, str) and cur.isdigit():
            return int(cur), True
        return fallback, True

    q4 = data.get("arch") == "qwen4exp_q4_lite"          # a Qwen4 .strata build on strata-q4-lite
    ctx_flag = "--max-ctx" if q4 else "--max-context"
    max_ctx, kept_ctx = keep(args.max_context, ctx_flag, 65536)
    kv_mode, kept_kv = keep(args.kv, "--kv", "q4_0")
    if q4 and args.kv is None and flag(before, "--kv") not in ("?", None):
        # A Qwen4 .strata config carries its own --kv word (the tiers ship int8, the documented
        # default for this path) and the engine grows the cache on the card. The Flash-Next
        # recipe default (q4_0, which is what makes 65536 fit a packed Flash-Next card) is not a
        # Qwen4 recommendation, so neither report it nor write it here unasked.
        kv_mode, kept_kv = flag(before, "--kv"), True
    resident, kept_res = keep(args.kv_resident, "--kv-resident", 32768)

    after = set_flags(before, max_ctx, kv_mode, resident, ctx_flag=ctx_flag, resident_ok=not q4)
    applied = set_keys(data, args.reasoning_budget, args.fit_max_tokens, args.close_retry)

    room = max_ctx - CLINE_BASELINE
    print(f"[ctx] config        : {cfg}")
    if q4:
        print("[ctx] Qwen4 .strata config: --max-ctx is the ceiling, --kv-resident is not a "
              "strata-q4-lite flag (it sizes K/V on the card), so this tool writes no --kv-resident")
    print(f"[ctx] {ctx_flag} : {flag(before, ctx_flag)} -> {max_ctx}"
          f"{'  (kept: pass ' + ctx_flag + ' to change it)' if kept_ctx else ''}")
    print(f"[ctx] task headroom : ~{room} tokens (n_ctx - Cline's {CLINE_BASELINE}-token baseline)")
    print(f"[ctx] KV            : {kv_mode}, {resident} cells resident in VRAM, whole K/V in pinned RAM"
          f"{'  (kept)' if kept_kv else ''}")
    print(f"[ctx] coder keys    : " + "; ".join(applied))
    if int(resident) < 20480:
        print("[ctx] WARNING: strata's --kv-resident minimum is 20480")
    if max_ctx > 65536 and kv_mode in ("fp16", "int8"):
        print(f"[ctx] WARNING: --kv {kv_mode} at {max_ctx} will likely not fit on a "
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
    # The json's `port` field is documentation of where the model lives. TWO STACKS, TWO TRUTHS:
    #   the OLD role configs -> H.CODER_URL is the truth (the coder moved 8989 -> 8787 on
    #   2026-11-24 and this field had been lying in every direction), so rewrite it;
    #   a QWEN4 INSTANCE config -> the LAUNCHER is the truth. launch-qwen4.sh passes --port
    #   explicitly and owns the instance's port; H.CODER_URL names the POOL's entry port, not
    #   the instance. Writing the pool's port into an instance config would make the config lie
    #   about its own endpoint, and the restart recipe below would put the instance on the port
    #   the pool is already holding -- a collision that reads as "the model never came up".
    _coder = int(H.CODER_URL.rsplit(":", 1)[-1].split("/")[0])
    _planner = int(H.PLANNER_URL.rsplit(":", 1)[-1].split("/")[0])
    _own = data.get("port")
    if q4:
        # Leave the field alone: launch-qwen4.sh passes --port explicitly and owns the
        # instance's port. The app's own templates name `port 8080` (the pool's PLANNER
        # entry) and `gpu [0, 1]`, so writing that field would put a model on a port the
        # pool is already holding. Warn if the field names a ROLE port instead.
        if isinstance(_own, int) and _own in (_coder, _planner):
            print(f"[ctx] !! this config's port ({_own}) names a ROLE port "
                  f"(H.CODER_URL/H.PLANNER_URL) -- a model bound there collides with the "
                  f"pool. Instances (:8180/:8181) and roles (:8080/:8787) stay apart")
        print(f"[ctx] port        : {_own} (documentation only; launch-qwen4.sh binds it)")
        _kill = "strata --serve.*qwen4"
        _recipe = ("cd /home/william-ament/Documents/strata/Strata\n"
                   "./launch-qwen4.sh --stop && ./launch-qwen4.sh")
    else:
        if _own != _coder:
            print(f"[ctx] port field    : {_own} -> {_coder} (hetero_lib.CODER_URL = {H.CODER_URL})")
            data["port"] = _coder
        _kill = "strata --serve.*coder-iq1_m"
        _recipe = ("cd /home/william-ament/Documents/strata/Strata\n"
                   ".venv/bin/python serve/server.py --engine strata --config " + str(cfg) + " --port " + str(_coder))
    cfg.write_text(json.dumps(data, indent=1) + "\n", encoding="utf-8")
    print(f"[ctx] wrote {cfg}")
    # For a Qwen4 config the probe is the POOL's entry (/health); for the old role config it
    # is the instance (/v1/models). Same port number, two different endpoints.
    tail = ("curl -s localhost:%s/health" % _coder if q4 else
            "curl -s localhost:%s/v1/models" % _coder)
    note = ("# the pool answers /health on :8080/:8787; instances (:8180/:8181) are bound by "
            "launch-qwen4.sh" if q4 else
            "# run-coder-iq1_m.sh carries its own --port, which WINS over this json's `port` field.")
    print(f"""
[ctx] Config updated. Restart the {("Qwen4 instance" if q4 else "coder server")} to load the new ceiling:

    pkill -f '{_kill}'
    {_recipe}

    {note}
    {tail}
    ./hetero_healthcheck.py
""")
    return 0


if __name__ == "__main__":
    sys.exit(main())
