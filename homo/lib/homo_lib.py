#!/usr/bin/env python3
"""Shared helpers for the HOMO orchestrator (stdlib only).

HOMO = homogeneous Cline orchestration: hetero's two-model role framework
(PLANNER on :8080 + CODER on :8787) virtualized onto ONE model -- LM Studio's
qwen4-35b-a3b-turbo-brilliance on localhost:1234.

The roles are NOT infra here. There is one endpoint, one model, one provider id;
role identity is carried entirely by the prompt (homo_orch.PLANNER_RULES /
CODER_RULES) plus an explicit [[role:planner]] / [[role:coder]] marker line at
the head of every leg's prompt -- the convention proven in
~/Documents/strata/Strata/qwen4_pool.py. Every leg is a fresh clite session that
assembles its context from disk artifacts (brief, TASK.md, ledger), so no
conversation memory crosses roles: "fresh context pulls" stay structural.

WHY THE PROVIDER ID IS "lmstudio"
  Verified against the installed clite 0.0.13 binary: its provider registry knows
  `lmstudio` (it sits in the built-in set alongside ollama/litellm for baseUrl
  defaulting). hetero used "openai-native" because Strata is a plain
  OpenAI-compatible server; LM Studio is one too (:1234/v1), so both ids work --
  homo pins the registered `lmstudio` id and overrides baseUrl to HOMO_URL. A
  provider KEY that is not a registered id answers `Unknown or disabled provider
  <key>` (hetero's original scar); selftest control S6 proves the payload shape
  before any GPU time is spent.

WHY EVERY WINDOW NUMBER IS MEASURED, NEVER TRANSCRIBED
  .homo.env records today's measurement as a COMMENT with its date. The live
  value comes from lmstudio_model_info() at round start (LM Studio's
  /api/v0/models carries max_context_length + loaded_context_length per model).
  hetero's stale-number scar (.hetero.env header) is the reason: a prompt that
  hard-codes a window becomes a lie the day the server config moves. homo_orch
  REFUSES to run legs when the probe fails, unless HOMO_ALLOW_UNMEASURED_WINDOW=1.
"""
from __future__ import annotations

import contextlib
import json
import os
import re
import shutil
import subprocess
import tempfile
import urllib.request
from datetime import datetime, timezone
from pathlib import Path

# The provider id `clite` understands for LM Studio (registered in 0.0.13's
# built-in set; verified by grepping the compiled binary). Env-overridable so an
# operator can pin "openai-native" against :1234/v1 if a future clite drops it.
PROVIDER_ID = os.environ.get("HOMO_PROVIDER", "lmstudio")

# The ONE endpoint both roles virtualize onto. Measured 2026-12-08: serving
# qwen4-35b-a3b-turbo-brilliance-200x-inst-reason-ai-agi-neo, type vlm,
# loaded_context_length 200192 (max 1048576). Re-measure with homo_launch.sh --check.
HOMO_URL = os.environ.get("HOMO_URL", "http://localhost:1234").rstrip("/")

# Seed for model-id resolution: LM Studio ids carry long suffixes that move, so
# match by substring (choose_model_id), never pin the full id in prose.
MODEL_SEED = os.environ.get("HOMO_MODEL_SEED", "qwen4-35b-a3b-turbo-brilliance")

# Role config root for BOTH legs. hetero needed two dirs because the endpoints
# differed; homo has one endpoint, so one dir -- role separation is structural
# (fresh session per leg), not filesystem.
ROLE_CONFIG_DIR = os.path.expanduser(os.environ.get("HOMO_CONFIG", "~/.cline-homo"))

# Measured on this machine: Cline's system prompt + tool schemas cost this many
# tokens on the FIRST iteration, before any task content (hetero measured 4831
# with the same clite line). Env-overridable; re-verify after a clite upgrade.
CLINE_BASELINE_TOKENS = int(os.environ.get("HOMO_CLINE_BASELINE", "4831"))
# --------------------------------------------------------------- clite resolution

def resolve_cline() -> str | None:
    """Return a usable path to the Cline CLI binary (`clite` or `cline`), or None.

    Preference order (ported from hetero_lib.resolve_cline): explicit
    CLINE_BIN/CLI_BIN override, ~/.local/bin (where npm's --prefix=~/.local
    install lands and which is ABSENT from a non-login shell's PATH), fixed
    paths, then PATH.
    """
    names = ("clite", "cline")
    candidates: list[str] = []
    env_hint = os.environ.get("CLINE_BIN") or os.environ.get("CLI_BIN")
    if env_hint:
        candidates.append(env_hint)
    local_bin = os.path.expanduser("~/.local/bin")
    for name in names:
        candidates.append(os.path.join(local_bin, name))
    for name in names:
        candidates.extend([f"/snap/bin/{name}", f"/usr/local/bin/{name}"])
    for part in os.environ.get("PATH", "").split(os.pathsep):
        for name in names:
            candidates.append(os.path.join(part, name))
    for cand in candidates:
        if not cand:
            continue
        if os.path.isfile(cand) and os.access(cand, os.X_OK):
            return cand
        found = shutil.which(cand)
        if found:
            return found
    return None


def bootstrap_path() -> str | None:
    """Put ~/.local/bin on PATH for this process so a bare `clite` resolves; return the binary."""
    path = resolve_cline()
    if path:
        bindir = os.path.dirname(path)
        parts = os.environ.get("PATH", "").split(os.pathsep)
        if bindir and bindir not in parts:
            os.environ["PATH"] = bindir + os.pathsep + os.environ.get("PATH", "")
    return path


def cline_version(cline_path: str | None) -> str | None:
    path = cline_path or "cline"
    try:
        r = subprocess.run([path, "--version"], capture_output=True, text=True, timeout=20)
        out = (r.stdout + r.stderr).strip()
        return out.splitlines()[0] if out else None
    except Exception as exc:  # noqa: BLE001
        return f"error: {exc}"
# --------------------------------------------------------------- server probing

def server_answering(base_url: str | None = None, timeout: float = 5.0) -> bool:
    """True when the HTTP server replies, whatever it has loaded (ported from hetero)."""
    base = (base_url or HOMO_URL).rstrip("/")
    for path in ("/v1/models", "/models", "/health", "/status"):
        try:
            req = urllib.request.Request(base + path, headers={"Accept": "application/json"})
            with urllib.request.urlopen(req, timeout=timeout) as resp:
                if 200 <= int(resp.status) < 300:
                    return True
        except Exception:  # noqa: BLE001 - try the next path
            continue
    return False


def lmstudio_model_info(base_url: str | None = None, timeout: float = 5.0) -> list[dict]:
    """Model dicts from LM Studio's /api/v0/models (falls back to OpenAI /v1/models).

    The /api/v0 listing is the richer one: it carries `type` ("vlm" for a vision
    variant), `state` ("loaded"), `max_context_length` and
    `loaded_context_length`. Measured 2026-12-08 on :1234. The OpenAI-shaped
    /v1/models answers only ids, so it is the fallback, not the source of truth
    for window numbers.
    """
    base = (base_url or HOMO_URL).rstrip("/")
    for path in ("/api/v0/models", "/v1/models"):
        try:
            req = urllib.request.Request(base + path, headers={"Accept": "application/json"})
            with urllib.request.urlopen(req, timeout=timeout) as resp:
                data = json.loads(resp.read().decode("utf-8"))
            items = data.get("data") if isinstance(data, dict) else None
            if isinstance(items, list) and items:
                return [m for m in items if isinstance(m, dict)]
        except Exception:  # noqa: BLE001 - try the next path
            continue
    return []


def choose_model_id(ids: list[str], seed: str | None = None) -> str:
    """Pick the served id matching `seed`: exact first, then substring, then first clean id.

    Substring matters here: LM Studio's served id is
    "qwen4-35b-a3b-turbo-brilliance-200x-inst-reason-ai-agi-neo" while the seed
    in .homo.env is the stable prefix. hetero's choose_model_id matched exactly
    only; a renamed suffix would silently fall through to ids[0].
    """
    if not ids:
        return ""
    if seed:
        for i in ids:
            if i == seed:
                return i
        subs = [i for i in ids if seed.lower() in i.lower()]
        if len(subs) == 1:
            return subs[0]
        if subs:
            # Ambiguous: prefer the longest id sharing the seed (most specific match).
            return max(subs, key=len)
    clean = [i for i in ids if i and i != "default"]
    return clean[0] if clean else ids[0]


def live_window(base_url: str | None = None, model_id: str | None = None,
                seed: str | None = None, baseline: int = CLINE_BASELINE_TOKENS) -> dict:
    """Measure the window THIS server will actually serve -- never transcribe it.

    Returns {"n_ctx", "max_ctx", "room", "type", "state", "model_id", "ok", "note"}.
    `room` = loaded context minus Cline's baseline prompt cost; ok=False when no
    model matching the seed is served or room < 2048 (hetero_lib.context_headroom's
    threshold: below that, Act mode cannot do real work).
    """
    models = lmstudio_model_info(base_url)
    ids = [m.get("id", "") for m in models if isinstance(m, dict) and m.get("id")]
    mid = model_id or choose_model_id(ids, seed if seed is not None else MODEL_SEED)
    if not mid:
        return {"n_ctx": 0, "max_ctx": 0, "room": 0, "type": "", "state": "",
                "model_id": "", "ok": False,
                "note": f"no model served at {base_url or HOMO_URL} (server down? seed={MODEL_SEED!r})"}
    entry = next((m for m in models if m.get("id") == mid), {})
    n_ctx = int(entry.get("loaded_context_length") or entry.get("max_context_length") or 0)
    max_ctx = int(entry.get("max_context_length") or n_ctx or 0)
    mtype = str(entry.get("type") or "")
    state = str(entry.get("state") or "")
    room = n_ctx - baseline if n_ctx else 0
    ok = room >= 2048
    note = (f"n_ctx={n_ctx:,} (max {max_ctx:,}), room={room:,} after Cline's ~{baseline}-token "
            f"prompt; type={mtype or '?'} state={state or '?'} model={mid}")
    return {"n_ctx": n_ctx, "max_ctx": max_ctx, "room": room, "type": mtype,
            "state": state, "model_id": mid, "ok": ok, "note": note}
# --------------------------------------------------------------- parallelism budget

def physical_cores() -> int:
    """Real cores, not hyperthreads (ported from hetero_lib.physical_cores)."""
    try:
        out = subprocess.run(["lscpu"], capture_output=True, text=True, timeout=10).stdout
        m = re.search(r"^Core\(s\):\s*(\d+)", out, re.M)
        if m:
            return max(1, int(m.group(1)))
    except Exception:  # noqa: BLE001
        pass
    try:
        return max(1, len(os.sched_getaffinity(0)))
    except Exception:  # noqa: BLE001
        return os.cpu_count() or 4


def mem_available_mb() -> int:
    """MemAvailable from /proc/meminfo (ported from hetero_lib.mem_available_mb)."""
    try:
        with open("/proc/meminfo", encoding="utf-8") as fh:
            for line in fh:
                if line.startswith("MemAvailable:"):
                    return int(line.split()[1]) // 1024
    except Exception:  # noqa: BLE001
        pass
    return 0


def _jobs_for(env_name: str, cores: int, mem_mb: int) -> int:
    """Resolve a -j value: env override wins; else min(cores, RAM//2GB), floor 1.

    The RAM cap is the hetero lesson: an uncapped -j on a box that also serves
    the model OOM-kills the server mid-round. Override per run with HOMO_BUILD_JOBS
    / HOMO_TEST_JOBS when you know better.
    """
    raw = os.environ.get(env_name, "").strip()
    if raw:
        try:
            return max(1, int(raw))
        except ValueError:
            pass
    by_ram = mem_mb // 2048 if mem_mb else cores
    return max(1, min(cores, by_ram) or 1)


def build_jobs() -> int:
    """-j for the compile gate (ported from hetero_lib.build_jobs)."""
    return _jobs_for("HOMO_BUILD_JOBS", physical_cores(), mem_available_mb())


def test_jobs() -> int:
    """-j for ctest (ported from hetero_lib.test_jobs; tests are lighter than compiles)."""
    return _jobs_for("HOMO_TEST_JOBS", physical_cores(), mem_available_mb())


def jobs_note() -> str:
    """One-line record of the parallelism actually used, for METRICS.jsonl."""
    return (f"cores={physical_cores()} mem_avail={mem_available_mb()}MB "
            f"build_j={build_jobs()} test_j={test_jobs()}")


# --------------------------------------------------------------- round funding

GATE_RESERVE_SECONDS = int(os.environ.get("HOMO_GATE_RESERVE", "900"))


def legs_for_item(max_rounds: int, prefetched: bool) -> int:
    """Legs one item can consume: 1 planner + max_rounds coder (prefetched plan skips the planner)."""
    return 1 + max(0, max_rounds) if not prefetched else max(0, max_rounds)


def rounds_fundable(seconds_left: int, leg_seconds: float, max_rounds: int,
                    reserve: int = GATE_RESERVE_SECONDS) -> int:
    """How many full rounds the deadline can still fund (>= 0; ported from hetero)."""
    if leg_seconds <= 0 or seconds_left <= reserve:
        return 0
    usable = seconds_left - reserve
    per_round = leg_seconds * max(1, max_rounds)
    return max(0, int(usable // per_round))
# --------------------------------------------------------------- handoff paths

HOMO_HANDOFF_DIR_DEFAULT = ".summaries/homo"


def handoff_dir() -> str:
    """Repo-relative (or absolute) dir where TASK.md / RESULT.md / METRICS.jsonl live."""
    return os.environ.get("HOMO_HANDOFF_DIR", HOMO_HANDOFF_DIR_DEFAULT)


def handoff_path(name: str, *more: str) -> str:
    """Join a name under the handoff dir. Returns STR -- never use Path `/` on it.

    hetero's scar: handoff paths built with pathlib operators produced platform-
    dependent separators inside prompts; keep every path string POSIX-shaped and
    let consumers split on "/" only.
    """
    parts = [handoff_dir(), name, *more]
    return "/".join(p for p in parts if p)


# --------------------------------------------------------------- clite provider config

def build_provider_payload(provider_id: str | None = None, base_url: str | None = None,
                            model_id: str = "") -> dict:
    """The providers.json shape clite 0.0.13's safeParse expects (mirrors hetero).

    Top-level keys are exactly {version, lastUsedProvider, providers}; the inner
    settings.provider is the REGISTERED id ("lmstudio"), baseUrl points at the
    OpenAI-compatible surface (:1234/v1). selftest control S6 asserts this shape.
    """
    pid = provider_id or PROVIDER_ID
    url = (base_url or HOMO_URL).rstrip("/")
    if not url.endswith("/v1"):
        url += "/v1"
    return {
        "version": 2,
        "lastUsedProvider": pid,
        "providers": {
            pid: {
                "settings": {
                    "provider": pid,
                    "baseUrl": url,
                    "model": {"id": model_id} if model_id else {},
                },
                "enabled": True,
            }
        },
    }


def write_role_config(role_dir: str | None = None, provider_id: str | None = None,
                      base_url: str | None = None, model_id: str = "") -> Path:
    """Write ~/.cline-homo/state/settings/providers.json (idempotent; called every round).

    Mirrors hetero_lib.write_role_config but for ONE config dir shared by both
    roles. Also mirrors the global settings file when present so clite's own
    defaults (theme, telemetry) do not differ between legs.
    """
    root = Path(role_dir or ROLE_CONFIG_DIR).expanduser()
    settings_dir = root / "state" / "settings"
    settings_dir.mkdir(parents=True, exist_ok=True)
    payload = build_provider_payload(provider_id, base_url, model_id)
    (settings_dir / "providers.json").write_text(json.dumps(payload, indent=2), encoding="utf-8")
    global_settings = Path.home() / ".cline" / "data" / "settings"
    if global_settings.is_dir():
        mirror = root / "state" / "settings"
        for f in global_settings.iterdir():
            dst = mirror / f.name
            if f.is_file() and not dst.exists():
                shutil.copy2(f, dst)
    return settings_dir


def locate_settings_dir(role_config: str | None = None) -> Path:
    """Where clite actually keeps providers.json for this config root (ported from hetero)."""
    root = Path(role_config or ROLE_CONFIG_DIR).expanduser()
    cand = root / "state" / "settings"
    return cand if cand.is_dir() else root


def data_dir_for(role_config: str | None = None) -> Path:
    """The `--data-dir` that PAIRS with locate_settings_dir (hetero's contract).

    clite puts sessions at <data-dir>/sessions and expects settings at
    <data-dir>/settings/providers.json; hetero pairs --config <role>/state/settings
    with --data-dir <role>/state. Mirror the pair exactly or providers load as zero.
    """
    return Path(role_config or ROLE_CONFIG_DIR).expanduser() / "state"


# --------------------------------------------------------------- snapshot isolation

@contextlib.contextmanager
def isolated_cwd(cwd: str, tag: str = "leg", snapshot: bool | None = None):
    """Yield a throwaway copy of `cwd` when HOMO_SNAPSHOT=1; else yield `cwd` itself.

    hetero's planner-snapshot isolation, kept structural: the PLANNER leg may run
    in a copy so its read-only intent is enforced by the filesystem, not just the
    prompt. Copy excludes .git/build/node_modules/__pycache__ (the planner reads
    source + handoff artifacts, never needs build output). Any failure degrades to
    running live rather than losing the round.
    """
    want = os.environ.get("HOMO_SNAPSHOT", "0").strip() in ("1", "true", "yes") if snapshot is None else snapshot
    cwd = str(cwd)
    if not want:
        yield cwd
        return
    tmp = tempfile.mkdtemp(prefix=f"homo-snap-{tag}-")
    try:
        shutil.copytree(
            cwd, tmp, symlinks=True, ignore_dangling_symlinks=True, dirs_exist_ok=True,
            ignore=shutil.ignore_patterns(".git", "build", "node_modules", "__pycache__", "*.pyc"),
        )
        yield tmp
    except Exception as exc:  # noqa: BLE001 - degrade to live cwd, never lose the round
        print(f"[homo] snapshot isolation failed ({exc}); running in live cwd {cwd}", flush=True)
        shutil.rmtree(tmp, ignore_errors=True)
        yield cwd
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
