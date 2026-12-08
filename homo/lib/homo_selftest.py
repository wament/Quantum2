#!/usr/bin/env python3
"""HOMO selftest: prove every check can go red WITHOUT touching the model.

Each control is offline by default (no GPU time, no network). `--live` adds S11, which
probes :1234 and asserts the served window -- run it from homo_launch.sh's gate so a dead
endpoint or a moved context setting fails loudly before any leg starts.

Exit code 0 only when every control passes; each prints ok/FAIL with its evidence.
"""
from __future__ import annotations

import json
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import homo_lib as L  # noqa: E402
import homo_metrics as M  # noqa: E402
import homo_orch as O  # noqa: E402

RESULTS = []


def control(name):
    def deco(fn):
        RESULTS.append((name, fn))
        return fn
    return deco


@control("S1 normalize_task_text strips preamble; empty plan trips the guard")
def s1():
    text = "I have everything I need. Verified state: 42 files.\n\n# TASK: fix the bug\nbody"
    body, stripped = O.normalize_task_text(text)
    assert body.startswith("# TASK:"), f"heading not found at cut point: {body[:60]!r}"
    assert stripped > 0, "preamble was not counted as stripped"
    fenced = O.normalize_task_text("```markdown\n# TASK: x\n```\n")
    assert fenced[0].startswith("# TASK:"), f"fence not unwrapped: {fenced[0][:40]!r}"
    empty, n = O.normalize_task_text("")
    guard_fires = (not empty.strip()) or len(empty.strip()) < 120 or not empty.lstrip().startswith("#")
    assert guard_fires and n == 0, "genuinely empty plan must return unchanged so main()'s guard fires"


@control("S2 task_item_mismatch catches C1c-vs-C3a; silent when no expectation")
def s2():
    plan = "# TASK: C1c -- repair the renderer\n## Files in scope\n- src/x.cpp: fix"
    assert O.task_item_mismatch(plan, "C3a") is True, "mismatch not detected"
    assert O.task_item_mismatch(plan, "C1c") is False, "matching item flagged as mismatch"
    assert O.task_item_mismatch(plan, None) is False, "no expectation must never fire"
    prose = "# TASK: general repair\nbody"
    assert O.task_item_mismatch(prose, "C3a") is False, "unparseable ids must not false-positive"


@control("S3 split_plan_chunks disjoint on '## Chunk N'; whole-plan fallback otherwise")
def s3():
    plan = ("# TASK: t\n## Chunk 1 of 2\n- a\n## Chunk 2 of 2\n- b\n")
    chunks = O.split_plan_chunks(plan, 2)
    assert len(chunks) == 2, f"expected 2 chunks, got {len(chunks)}"
    joined = "\n".join(chunks)
    assert "- a" in joined and "- b" in joined, "content lost in split"
    assert O.split_plan_chunks(plan, 1) == [plan.strip()], "n<=1 must return whole plan"
    assert O.split_plan_chunks("no markers here", 3) == ["no markers here"], "fallback broken"


@control("S4 trim_log keeps error lines and honours the char budget")
def s4():
    log = "\n".join(f"passing test line {i}" for i in range(500)) + "\nFAILED test_x\nerror: boom\n"
    out = O.trim_log(log, budget=200)
    assert "FAILED test_x" in out and "error: boom" in out, "failure lines were dropped"
    assert len(out) <= 320, f"budget exceeded: {len(out)}"


@control("S5 role templates format cleanly, carry markers, and hold NO hard-coded window literals")
def s5():
    fields = dict(task_rel="t", brief_rel="b", result_rel="r", coder_window="{X}",
                  coder_room="{Y}", read_budget_tokens="{Z}", read_budget_chars="{W}",
                  build_jobs="4", test_jobs="2", build_dir="build")
    p = O.PLANNER_RULES.format(**fields)
    c = O.CODER_RULES.format(**{k: v for k, v in fields.items() if k != "read_budget_tokens"})
    assert "[[role:planner]]" in p.splitlines()[0], "planner marker missing from first line"
    assert "[[role:coder]]" in c.splitlines()[0], "coder marker missing from first line"
    # THE stale-number scar control: a 6+ digit literal inside a template is a transcribed
    # window number waiting to go stale. Templates may only carry {placeholders}.
    for name, tpl in (("PLANNER_RULES", O.PLANNER_RULES), ("CODER_RULES", O.CODER_RULES)):
        lits = re.findall(r"\b\d{6,}\b", tpl)
        assert not lits, f"{name} hard-codes window literal(s): {lits}"
    assert "{coder_window}" not in p and "{coder_room}" not in c, "placeholder survived formatting"


@control("S6 provider payload shape matches clite 0.0.13's safeParse contract")
def s6():
    payload = L.build_provider_payload(L.PROVIDER_ID, L.HOMO_URL, "some-model")
    assert set(payload.keys()) == {"version", "lastUsedProvider", "providers"}, f"top-level keys: {set(payload)}"
    pid = payload["lastUsedProvider"]
    assert pid in payload["providers"], "provider key != lastUsedProvider"
    inner = payload["providers"][pid]["settings"]
    assert inner["provider"] == pid, "inner provider field must equal the registered id"
    assert inner["baseUrl"].endswith("/v1"), f"baseUrl must target the OpenAI surface: {inner['baseUrl']}"
    again = json.loads(json.dumps(payload))
    assert again == payload, "payload is not JSON-stable"
@control("S7 handoff_path returns str and honours the env override at call time")
def s7():
    old = os.environ.get("HOMO_HANDOFF_DIR")
    try:
        os.environ["HOMO_HANDOFF_DIR"] = ".summaries/homo-test"
        p = L.handoff_path(O.TASK_FILE)
        assert isinstance(p, str), f"handoff_path must return str (hetero Path-`/` scar), got {type(p)}"
        assert p == ".summaries/homo-test/TASK.md", f"unexpected path: {p}"
    finally:
        if old is None:
            os.environ.pop("HOMO_HANDOFF_DIR", None)
        else:
            os.environ["HOMO_HANDOFF_DIR"] = old


@control("S8 round-funding arithmetic clamps at zero and counts legs correctly")
def s8():
    assert L.rounds_fundable(10_000, 600.0, 2) >= 0
    assert L.rounds_fundable(0, 600.0, 2) == 0, "no time left must fund zero rounds"
    assert L.rounds_fundable(10_000, 0.0, 2) == 0, "zero-cost leg must not divide by zero into nonsense"
    assert L.legs_for_item(3, prefetched=False) == 4, "planner + 3 coder legs"
    assert L.legs_for_item(3, prefetched=True) == 3, "prefetched plan skips the planner leg"


@control("S9 .homo.env parses as shell and exports the required keys")
def s9():
    env_file = Path(__file__).resolve().parent.parent / ".homo.env"
    assert env_file.is_file(), f"{env_file} missing"
    r = subprocess.run(["bash", "-n", str(env_file)], capture_output=True, text=True)
    assert r.returncode == 0, f".homo.env is not valid shell: {r.stderr}"
    content = env_file.read_text(encoding="utf-8")
    for key in ("HOMO_URL", "HOMO_PROVIDER", "HOMO_MODEL_SEED", "HOMO_CONFIG", "HOMO_HANDOFF_DIR"):
        assert re.search(rf"^export {key}=", content, re.M), f"{key} not exported by .homo.env"


@control("S10 isolated_cwd: snapshot writes land in the copy; live mode writes through")
def s10():
    with tempfile.TemporaryDirectory() as td:
        src = Path(td) / "tree"
        (src / "sub").mkdir(parents=True)
        (src / "keep.txt").write_text("original", encoding="utf-8")
        os.environ["HOMO_SNAPSHOT"] = "1"
        try:
            with L.isolated_cwd(str(src), tag="selftest") as leg:
                assert Path(leg).resolve() != src.resolve(), "snapshot mode must yield a copy"
                (Path(leg) / "keep.txt").write_text("modified", encoding="utf-8")
                (Path(leg) / "new.txt").write_text("x", encoding="utf-8")
            assert (src / "keep.txt").read_text(encoding="utf-8") == "original", "snapshot write leaked to live tree"
            os.environ["HOMO_SNAPSHOT"] = "0"
            with L.isolated_cwd(str(src), tag="selftest") as leg:
                assert Path(leg).resolve() == src.resolve(), "live mode must yield the real cwd"
        finally:
            os.environ.pop("HOMO_SNAPSHOT", None)


@control("S12 jobs helpers return >=1 and honour env overrides")
def s12():
    old = {k: os.environ.get(k) for k in ("HOMO_BUILD_JOBS", "HOMO_TEST_JOBS")}
    try:
        os.environ["HOMO_BUILD_JOBS"] = "7"
        os.environ["HOMO_TEST_JOBS"] = "not-a-number"
        assert L.build_jobs() == 7, "env override ignored"
        assert L.test_jobs() >= 1, "garbage override must fall back to computed value"
    finally:
        for k, v in old.items():
            if v is None:
                os.environ.pop(k, None)
            else:
                os.environ[k] = v


def s11_live():
    probe = L.live_window()
    assert probe["ok"], f"live probe failed: {probe['note']}"
    assert probe["n_ctx"] >= 8192, f"served window implausibly small: {probe['n_ctx']}"
    ids = [m.get("id", "") for m in L.lmstudio_model_info()]
    chosen = L.choose_model_id(ids, L.MODEL_SEED)
    assert chosen and L.MODEL_SEED.lower() in chosen.lower(), f"seed did not resolve: {chosen!r} among {ids}"


def run(live: bool = False) -> int:
    controls = list(RESULTS)
    if live:
        controls.append(("S11 live endpoint probe", s11_live))
    failed = 0
    for name, fn in controls:
        try:
            fn()
            print(f"  ok   {name}", flush=True)
        except Exception as exc:  # noqa: BLE001 - a control that raises IS red
            failed += 1
            print(f"  FAIL {name}\n         {type(exc).__name__}: {exc}", flush=True)
    total = len(controls)
    print(f"[homo-selftest] {total - failed}/{total} controls green"
          + (" (LIVE)" if live else " (offline)"), flush=True)
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(run(live="--live" in sys.argv))
