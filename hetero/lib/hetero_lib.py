#!/usr/bin/env python3
"""Shared helpers for the heterogeneous Cline orchestrator (stdlib only).

Roles and endpoints, verified live on this machine on 2026-11-15:

  PLANNER / REASONER   Strata @8080   "swift-1.5-iq3_s"
                       --max-context 262144, --kv int8 --kv-resident 32768, --vision + mmproj
                       -> text+image, tool-calling OK
  CODER / WORKER       Strata @8787   "qwen3.8-flash-next-coder-iq1_m"
                       --max-context 65536, --kv q4_0 --kv-resident 32768, no --vision
                       -> text only, tool-calling OK
                       (raised from 8192; 8192 left only ~3.3k usable tokens and made real
                       coding tasks impossible -- see hetero_README.md)

WHY THE PROVIDER TYPE IS "openai-native"
  `clite` has no provider named after your server. The provider id meaning "any
  OpenAI-compatible /v1 endpoint" is `openai-native` -- `clite auth openai -b <url>` writes
  exactly that id. A providers.json entry whose "provider" field is the *map key* (e.g.
  "strata-8080") names no provider type at all, and the CLI answers
      Unknown or disabled provider "strata-8080"
  which is precisely the string the old orchestrator left sitting in PLAN.md.

WHY <role>/state/settings/providers.json
  `--data-dir D` puts state at D (sessions/, db/, logs/) and settings at
  D/settings/providers.json; `--config` must point AT that settings directory. The old
  helper wrote D/data/settings/ and passed D itself, so Cline loaded no providers.json and
  every role fell back to the global config.
"""
from __future__ import annotations

import json
import os
import re
import shutil
import subprocess
import urllib.request
from datetime import datetime, timezone
from pathlib import Path

# The provider id `clite` understands for "OpenAI-compatible endpoint at baseUrl".
PROVIDER_TYPE = "openai-native"

# Endpoints as they actually run here (see strata-swift-iq3_s.json / strata-coder-iq1_m.json).
# Both are env-overridable. The coder moved 8989 -> 8787 on 2026-11-24 and the literal had to
# be chased through 12 files (harness, env, role config, launcher, docs) — a port that lives in
# prose is a port that drifts, and a doc that names a dead port sends the next window probing
# a socket that answers nothing. One line in .hetero.env is now the whole change.
PLANNER_URL = os.environ.get("HETERO_PLANNER_URL", "http://localhost:8080")
CODER_URL = os.environ.get("HETERO_WORKER_URL", "http://localhost:8787")

# Provider *keys*. In `clite`'s providers.json the map key is NOT a free-form label -- it is
# looked up in the built-in provider registry (`hasProvider`/`normalizeProviderId`), so a key
# like "strata-8080" answers `Unknown or disabled provider "strata-8080"` no matter what the
# inner "provider" field says. Both roles therefore use the real OpenAI-compatible id; they
# stay isolated from each other by their own config dir, not by the key.
PROVIDER_KEY = PROVIDER_TYPE
PLANNER_KEY = PROVIDER_TYPE
CODER_KEY = PROVIDER_TYPE

# Role config roots.
PLANNER_DIR = os.path.expanduser("~/.cline-planner")
CODER_DIR = os.path.expanduser("~/.cline-worker")

# Measured on this machine: Cline's system prompt + tool schemas cost this many tokens on
# the FIRST iteration, before any task content. Anything near a server's n_ctx is a hard
# fail -- llama.cpp/strata answers HTTP 400 and never truncates.
CLINE_BASELINE_TOKENS = 4831

# The coder's ceiling. This is a FALLBACK, not the truth: the live value is read off the
# server by hetero_phase.coder_window() and handed to the metrics layer as HETERO_CODER_ROOM.
# It sat at 65,536 / 60,705 long after this box moved to 131,072, and CODER_RULES quoted
# that stale number to the coder on every round: the B2b coder ran a 106,332-token prompt
# while its own instructions told it the window was 60.7k. A constant that describes a
# window the machine no longer runs is a fuel gauge that lies, so HETERO_CODER_N_CTX
# overrides it and the default now matches what the coder endpoint actually serves.
CODER_N_CTX = int(os.environ.get("HETERO_CODER_N_CTX", "131072"))
CODER_HEADROOM = CODER_N_CTX - CLINE_BASELINE_TOKENS   # 126,241 tokens at 131,072


# ------------------------------------------------------- CPU parallelism (shared)
# WHY THIS LIVES HERE, AND WHY IT IS A FUNCTION AND NOT A NUMBER.
# The gate's job count was hard-coded in FOUR places at THREE different values: `-j8` in
# hetero_phase.py's DEFAULT_CHECK_CMD, `-j8` again in hetero_phase.sync_build(), `-j4` in
# hetero_orch.py's --check-cmd default, `-j4` in hetero_setup.py's printed command -- and in
# that same orchestrator default, `ctest` carried NO `-j` at all, i.e. the 660-case suite ran
# one case at a time. On this box (i9-13900KF: 8 P-cores + 16 E-cores = 24 physical cores,
# 32 logical) that leaves most of the machine idle during the one phase of a round that is
# pure local compute, which is the phase the operator watches in btop.
#
# THE NUMBER IS MEMORY-CAPPED, NOT CORE-CAPPED, AND BOTH HALVES ARE MEASURED HERE.
# The two Strata servers hold ~84 GB of the 94 GB in their resident expert arenas (see
# launch-both.sh's header), so a few GB is all the gate gets; measured on this tree
# 2026-11-26 with /usr/bin/time -v, the heaviest translation unit (src/GameRenderer.cpp,
# 2,336 lines) peaks at 378 MB of RSS compiling at -j1. The repo's own record is that a -j8
# build plus the 662-test suite bottoms at 4.42 GB MemAvailable. A blind `-j32` is therefore
# not "faster": it is the swap storm that makes a leg run slow, and a leg that runs slow hits
# its wall-clock deadline and is killed -- the `rc 124 / LEG HIT ITS WALL / no_run_result`
# signature in the phase ledger. So jobs = min(cores, RAM the gate can actually spend), with
# an env override for the operator who knows better than the measurement (servers stopped,
# 90 GB free: HETERO_BUILD_JOBS=32 uses the whole box).
CPU_COUNT = os.cpu_count() or 1
MB_PER_BUILD_JOB = int(os.environ.get("HETERO_MB_PER_BUILD_JOB", "512"))   # 378 MB measured, rounded up
MB_PER_TEST_JOB = int(os.environ.get("HETERO_MB_PER_TEST_JOB", "200"))     # a Catch2 case is small
RAM_HEADROOM_MB = int(os.environ.get("HETERO_RAM_HEADROOM_MB", "1536"))    # link step + OS
MIN_JOBS = int(os.environ.get("HETERO_MIN_JOBS", "2"))                     # never serialize


def physical_cores() -> int:
    """Distinct physical cores (SMT siblings collapsed), read from sysfs; 0 when unknown.

    This box is a hybrid i9-13900KF: 8 P-cores with SMT (16 threads) + 16 E-cores (16 threads)
    Counting the sysfs FILES is wrong (there is one per logical CPU, so this box reports 32,
    not 24): the count is the number of DISTINCT sibling groups. cpu0's list is `0-1` and
    cpu1's is `0-1` -- one core, two files; cpu16's is `16` alone -- one E-core, no SMT.
    """
    groups = set()
    try:
        siblings = sorted(Path("/sys/devices/system/cpu").glob("cpu[0-9]*/topology/thread_siblings_list"))
    except Exception:  # noqa: BLE001 - no sysfs (non-Linux) is a hint, not a failure
        return 0
    for path in siblings:
        try:
            txt = path.read_text().strip()
        except Exception:  # noqa: BLE001 - a cpu that vanished mid-read is not a core
            continue
        cpus = set()
        for part in txt.split(","):
            part = part.strip()
            if "-" in part:
                lo, _, hi = part.partition("-")
                if lo.isdigit() and hi.isdigit():
                    cpus.update(range(int(lo), int(hi) + 1))
            elif part.isdigit():
                cpus.add(int(part))
        if cpus:
            groups.add(frozenset(cpus))
    return len(groups)


def mem_available_mb() -> int:
    """MemAvailable from /proc/meminfo; a huge number when it cannot be read.

    MemAvailable (not MemFree) is the right signal: it counts the page cache the kernel can
    drop, and the models' expert arena is mmap'd file-backed RAM this box leans on constantly.
    Unreadable (non-Linux, sandbox) means "assume there is room" -- the cap is a safety
    brake, and a brake that fires when the gauge is broken would serialize every build.
    """
    try:
        for line in Path("/proc/meminfo").read_text(encoding="utf-8").splitlines():
            if line.startswith("MemAvailable:"):
                return int(line.split()[1]) // 1024
    except Exception:  # noqa: BLE001 - no /proc/meminfo is not an error, it is a hint
        return 1 << 20
    return 1 << 20


def _jobs_for(per_job_mb: int, env_name: str) -> int:
    """min(cores, spare RAM / per-job footprint), with `env_name` overriding everything."""
    raw = os.environ.get(env_name, "").strip()
    if raw:
        try:
            n = int(raw)
            if n > 0:
                return max(1, min(n, CPU_COUNT))
        except ValueError:
            print(f"[jobs] {env_name}={raw!r} is not an integer -- using the measured default")
    spare = max(0, mem_available_mb() - RAM_HEADROOM_MB)
    return int(max(MIN_JOBS, min(CPU_COUNT, spare // max(1, per_job_mb))))


def build_jobs() -> int:
    """Parallel compile jobs the build gate may use. Override: HETERO_BUILD_JOBS=N."""
    return _jobs_for(MB_PER_BUILD_JOB, "HETERO_BUILD_JOBS")


def test_jobs() -> int:
    """Parallel ctest jobs. CTest cases are small, so this is core-limited, not RAM-limited.
    Override: HETERO_TEST_JOBS=N."""
    return _jobs_for(MB_PER_TEST_JOB, "HETERO_TEST_JOBS")


# A postcheck's ceiling, in seconds. The manifests write `ctest -R "Simulator:"` with NO -j,
# so that subset runs the whole group SERIALLY: measured 2026-12-04 it sat 7.5 min inside the
# launch gate, and run_postchecks passed no `timeout=` at all, so nothing bounded it. A gate
# that can hang forever is not a gate. This is the backstop, deliberately far above any real
# check -- a leg's own TIMEOUT is the binding limit, and a check that hits this one is a
# check to fix, not a check to tune this number down toward. Override: HETERO_POSTCHECK_S.
POSTCHECK_TIMEOUT_S = 1800


def postcheck_timeout_s() -> int:
    """One postcheck's ceiling. Generous by design; see POSTCHECK_TIMEOUT_S."""
    try:
        n = int(os.environ.get("HETERO_POSTCHECK_S", POSTCHECK_TIMEOUT_S))
    except (TypeError, ValueError):
        return POSTCHECK_TIMEOUT_S
    return n if n > 0 else POSTCHECK_TIMEOUT_S


def jobs_note() -> str:
    """One line, printed at gate time, so nobody has to guess where a `-j` came from."""
    phys = physical_cores()
    cores = f"{CPU_COUNT} logical CPUs" + (f" / {phys} physical cores" if phys and phys != CPU_COUNT else "")
    return (f"build -j{build_jobs()} / test -j{test_jobs()} of {cores}; "
            f"MemAvailable {mem_available_mb()} MB, {MB_PER_BUILD_JOB} MB/job, "
            f"{RAM_HEADROOM_MB} MB headroom; override with HETERO_BUILD_JOBS / HETERO_TEST_JOBS")


# --------------------------------------------------------------- leg funding (shared)
# The arithmetic that killed the 2026-11-20 Part B night. An item was authorized
#   1 planner leg + 3 coder legs  at `TIMEOUT: 5400`  =  21,600s = 6h
# inside a
#   --item-timeout 10800  =  3h  wall-clock SIGKILL.
# The queue SIGKILLed hetero_phase.py mid-write, the tree stayed dirty, and every item
# behind it died in the clean-tree preflight in 0.5s each. The fix is that the DRIVER
# knows its own deadline: it sizes --max-rounds to the legs it can actually pay for and
# refuses to start an item it cannot fund. All three layers use these numbers.
GATE_RESERVE_SECONDS = int(os.environ.get("HETERO_GATE_RESERVE", "900"))


def legs_for_item(max_rounds: int, prefetched: bool = False) -> int:
    """Agent legs one item issues: 1 planner leg to author TASK.md, then 1 coder leg per
    verify round (hetero_orch.verify_loop runs the gate, then hands the coder a leg, up to
    --max-rounds times).

    `prefetched=True` means THIS item's planner leg already ran -- it was authored during
    the PREVIOUS item's coder leg (pipelining, layer 3). The leg is spent, so the item's
    remaining cost is `max_rounds` coder legs, not 1 + max_rounds. Default False keeps the
    serial arithmetic byte-for-byte: an item whose task was authored in the same item pays
    for the planner leg.
    """
    return max_rounds if prefetched else 1 + max_rounds


def prefetch_leg_seconds(leg_timeout: int) -> int:
    """What a PREFETCHED planner leg costs: one leg timeout.

    The prefetch runs during the previous item's coder leg, so it is free in wall clock
    ONLY when the coder leg is longer than the planner leg. Measured on 178 items: the
    planner leg is 600-900 s and the coder leg is 879-1,179 s, so a depth-1 prefetch fits
    with room to spare. When it does not fit, the prefetch spills into the item's own
    wall clock and the funding math has to see it -- which is why this is a function and
    not a comment.
    """
    return int(leg_timeout)


def rounds_fundable(remaining: float, leg_timeout: int,
                    gate_reserve: int = GATE_RESERVE_SECONDS,
                    prefetched: bool = False) -> int:
    """The largest --max-rounds whose legs fit inside `remaining` seconds.

    0 means not even a planner leg plus one coder leg fits, so the item MUST NOT start:
    a leg killed mid-write leaves the tree dirty, and a dirty tree self-cancels every
    item behind it.

    `prefetched` drops the planner leg from the bill (see legs_for_item). Default False
    reproduces the serial formula exactly.

    The result is CLAMPED at 0. The docstring promises "0 means the item MUST NOT start",
    and floor division on a small `remaining` returns a NEGATIVE, which is not 0 and not a
    round count. hetero_phase.py's caller wraps this in max(0, ...) and never noticed;
    hetero_overnight.py:876 calls `min(args.max_rounds, rounds_fundable(wall, leg))` with
    NO clamp, so a negative went straight toward `--max-rounds -1`. Fixing the function
    rather than the caller is the point: the contract is the function's.
    """
    if remaining <= 0 or leg_timeout <= 0:
        return 0
    planner_legs = 0 if prefetched else 1
    return max(0, int((remaining - gate_reserve - planner_legs * leg_timeout) // leg_timeout))




# The handoff medium: ONE markdown directory, addressed RELATIVE TO THE REPO ROOT.
# This is the single source of truth -- hetero_orch.py and hetero_metrics.py both resolve
# it through handoff_dir(), and `--handoff-dir` / HETERO_HANDOFF_DIR override it at run
# time. It stays a plain repo-relative STRING on purpose: every path hetero_metrics
# compares (git porcelain output, ALWAYS_ALLOWED, the read audit) is repo-relative, so
# normalising to an absolute path would break the comparison rather than fix it.
HETERO_HANDOFF_DIR = ".summaries/0.5"


def handoff_dir() -> str:
    """The handoff dir, read AT CALL TIME so a run can repoint it via the environment.

    Returns a repo-relative string -- see the comment above. hetero_orch.main() sets
    HETERO_HANDOFF_DIR from --handoff-dir before the first M.baseline() call, so the
    orchestrator and the measurement layer always agree on one directory.
    """
    return os.environ.get("HETERO_HANDOFF_DIR", HETERO_HANDOFF_DIR)


def handoff_path(name: str, *more: str) -> str:
    """One path under the handoff dir, as a repo-relative STRING.

    The dir is a str on purpose (see HETERO_HANDOFF_DIR), which means the `/` operator is
    NOT available on it -- and A1a shipped exactly that bug. It converted HANDOFF_DIR from
    Path to str and left four `HANDOFF_DIR / X` expressions behind in hetero_orch.planner()
    and coder(); the A1b round died 26 seconds in on the first line of planner() with
    `unsupported operand type(s) for /: 'str' and 'str'`. Nothing in the suite, the
    selftest, the healthcheck or A1a's own postchecks calls those functions, and A1a's
    DONE_WHEN probe exercised `ledger()` -- which builds its path as
    `Path(cwd) / HANDOFF_DIR` and so survived. One of three handoff users was probed, and
    it was the one that worked.

    Every handoff path now comes through here, and hetero_healthcheck._probe_handoff()
    calls it for each name, and scans the harness for a surviving `/`, BEFORE a round is
    allowed to launch.
    """
    return "/".join([handoff_dir(), name, *more])


def resolve_cline() -> str | None:
    """Return a usable path to the Cline CLI binary (`clite` or `cline`), or None.

    Preference order: explicit CLINE_BIN/CLI_BIN override, ~/.local/bin (where npm's
    --prefix=~/.local install lands, and which is ABSENT from a non-login shell's PATH),
    then fixed paths, then PATH. `clite` is the current npm-distributed Cline CLI
    (@cline/cli); `cline` covers older /snap installs so both remain usable.
    """
    names = ("clite", "cline")
    candidates = []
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


def server_answering(base_url: str, timeout: float = 5.0) -> bool:
    """True when the HTTP server replies, whatever it has loaded.

    WHY THIS IS SEPARATE FROM fetch_models. fetch_models raises when the id list is EMPTY,
    which conflates two states that need opposite verdicts: a server that is DOWN, and a
    server that is UP with its engine UNLOADED. The layer split makes the second state the
    DESIGNED steady state -- two models spanning both cards cannot both be resident, so
    --idle-unload gives the idle server's VRAM back and the before_load hook ping-pongs the
    cards at each handover. Measured 2026-12-03: with --idle-unload 300 set, the coder
    answers GET /models with HTTP 200 and {"data": []}, and hetero_healthcheck read that as
    "UNREACHABLE" and BLOCKED the launch of a sprint that was perfectly healthy. A gate that
    fires on the state the design intends is trap 18's family: a control that cannot act on
    the record it is reading.

    This answers the narrow question -- is the process serving HTTP? -- and nothing else.
    It does not assert a model is loaded, and callers must not read it as that.
    """
    base = base_url.rstrip("/")
    for path in ("/v1/models", "/models", "/health", "/status"):
        try:
            req = urllib.request.Request(base + path, headers={"Accept": "application/json"})
            with urllib.request.urlopen(req, timeout=timeout) as resp:
                if 200 <= int(resp.status) < 300:
                    return True
        except Exception:  # noqa: BLE001 - try the next path
            continue
    return False


def fetch_models(base_url: str, timeout: float = 5.0) -> tuple[str, list[str]]:
    """Return (url_used, [ids]) from a server's /models listing (/v1/models then /models)."""
    base = base_url.rstrip("/")
    for path in ("/v1/models", "/models"):
        url = base + path
        try:
            req = urllib.request.Request(url, headers={"Accept": "application/json"})
            with urllib.request.urlopen(req, timeout=timeout) as resp:
                data = json.loads(resp.read().decode("utf-8"))
        except Exception:  # noqa: BLE001 - try the next path
            continue
        items = data.get("data") or data.get("models") if isinstance(data, dict) else None
        ids = [m.get("id") for m in (items or []) if isinstance(m, dict) and m.get("id")]
        if ids:
            return url, ids
    raise RuntimeError(f"no reachable /models listing from {base}")


def choose_model_id(ids: list[str], seed: str | None = None) -> str:
    """Pick the best served id, preferring a match to the expected seed."""
    if not ids:
        return seed or ""
    if seed and any(i == seed for i in ids):
        return seed
    clean = [i for i in ids if i and i != "default"]
    return clean[0] if clean else ids[0]


def _iso_now() -> str:
    return datetime.now(timezone.utc).replace(microsecond=0).isoformat().replace("+00:00", "Z")


def fetch_model_meta(base_url: str, model_id: str, timeout: float = 5.0):
    """Return (n_ctx, input_modalities) for one served model from the /v1/models meta block.

    The strata server publishes both: `meta.n_ctx` (the hard ceiling -- requests over it are
    rejected with HTTP 400, never truncated) and `architecture.input_modalities`
    (["text","image"] for the vision planner, ["text"] for the coder).
    Returns (None, None) when the server is unreachable or predates the meta block.
    """
    base = base_url.rstrip("/")
    for path in ("/v1/models", "/models"):
        try:
            req = urllib.request.Request(base + path, headers={"Accept": "application/json"})
            with urllib.request.urlopen(req, timeout=timeout) as resp:
                data = json.loads(resp.read().decode("utf-8"))
        except Exception:  # noqa: BLE001
            continue
        for m in (data.get("data") or data.get("models") or []):
            if isinstance(m, dict) and m.get("id") == model_id:
                meta = m.get("meta") or {}
                arch = m.get("architecture") or {}
                return meta.get("n_ctx"), arch.get("input_modalities")
    return None, None


def server_health(base_url: str, timeout: float = 5.0) -> dict:
    """GET /health as a dict, or {} when the server does not answer it.

    Strata's /health answers WITH THE ENGINE UNLOADED and carries the configured
    `max_context`, the served `model`, and a `loaded` flag -- measured 2026-12-03 on the
    coder: {"status":"ok","max_context":131072,"model":"qwen3.8-flash-next-coder-iq1_m",
    "loaded":false,"service":"strata"}. That is what makes the context probe answerable
    while the layer split keeps the model paged out, WITHOUT the healthcheck having to know
    where the Strata config lives: the server is the source of truth for its own window,
    which is the rule this harness already follows (a prompt that hard-codes the window is
    how the old 65,536 became a lie).
    """
    base = base_url.rstrip("/")
    try:
        req = urllib.request.Request(base + "/health", headers={"Accept": "application/json"})
        with urllib.request.urlopen(req, timeout=timeout) as resp:
            data = json.loads(resp.read().decode("utf-8"))
        return data if isinstance(data, dict) else {}
    except Exception:  # noqa: BLE001
        return {}


def context_headroom(base_url: str, model_id: str, baseline: int = CLINE_BASELINE_TOKENS):
    """Return (n_ctx, room, ok, note): how much task context a role can actually carry.

    `room` = n_ctx - baseline. ok is False when room is too small for Cline Act mode to do
    real work (a source file plus a plan chunk needs several thousand tokens of headroom).
    """
    n_ctx, modalities = fetch_model_meta(base_url, model_id)
    if not n_ctx:
        # The engine may be UNLOADED, which is the designed steady state under the layer
        # split -- not a dead server. /health carries the configured window, so the probe
        # stays answerable and the gate stays real: the number checked is the number the
        # server will load with, and a window that is too small still fails here.
        h = server_health(base_url)
        if h.get("max_context"):
            n_ctx = int(h["max_context"])
            state = "loaded" if h.get("loaded") else "engine UNLOADED"
            modalities = h.get("input_modalities") or (["text"] if not h.get("images") else ["text", "image"])
            room = int(n_ctx) - int(baseline)
            if room < 2048:
                return n_ctx, room, False, (
                    f"only {room} tokens of task headroom after Cline's ~{baseline}-token "
                    f"system prompt; raise --max-context on this server"
                )
            return n_ctx, room, True, (f"{room} tokens of task headroom; modalities={modalities}; "
                                       f"n_ctx from /health ({state}, model={h.get('model')})")
        return None, None, False, "n_ctx unknown (server down or no meta block)"
    room = int(n_ctx) - int(baseline)
    if room < 2048:
        return n_ctx, room, False, (
            f"only {room} tokens of task headroom after Cline's ~{baseline}-token system "
            f"prompt; raise --max-context on this server"
        )
    return n_ctx, room, True, f"{room} tokens of task headroom; modalities={modalities}"


def build_provider_payload(provider_id: str, base_url: str, model_id: str) -> dict:
    """providers.json payload pinning one OpenAI-compatible local provider.

    Shape is byte-for-byte what `clite auth openai -b <url> -m <id>` writes (verified on this
    machine): the inner "provider" is the TYPE ("openai-native"), the key is only a label, and
    baseUrl carries the /v1 suffix. Two traps this avoids:

      * Cline's reader runs `safeParse` and, on failure, returns an EMPTY provider map -- so a
        single stray key silently yields "Unknown or disabled provider <key>" with no hint that
        the file was rejected. "modes": {} is exactly such a stray key.
      * "provider": <key-name> (e.g. "strata-8080") names no provider type at all.
    """
    return {
        "version": 1,
        "lastUsedProvider": provider_id,
        "providers": {
            provider_id: {
                "settings": {
                    "provider": PROVIDER_TYPE,
                    "apiKey": "not-needed",
                    "model": model_id,
                    "baseUrl": base_url.rstrip("/") + "/v1",
                },
                "updatedAt": _iso_now(),
                "tokenSource": "manual",
            }
        },
    }


def write_role_config(role_dir: str, provider_id: str, base_url: str, model_id: str) -> Path:
    """Write <role_dir>/state/settings/providers.json and mirror global-settings.json.

    `--data-dir <role_dir>/state` pairs with `--config <role_dir>/state/settings`; that is the
    layout Cline itself creates, so write there and nowhere else.
    """
    settings = Path(role_dir) / "state" / "settings"
    settings.mkdir(parents=True, exist_ok=True)
    (settings / "providers.json").write_text(
        json.dumps(build_provider_payload(provider_id, base_url, model_id), indent=2) + "\n",
        encoding="utf-8",
    )
    src = Path(os.path.expanduser("~/.cline/data/settings"))
    if src.exists():
        for name in ("global-settings.json", "cline_mcp_settings.json"):
            candidate = src / name
            if candidate.exists():
                shutil.copy(candidate, settings / name)
    return settings / "providers.json"


def locate_settings_dir(base_dir: str) -> str:
    """Return the directory under base_dir that actually holds providers.json.

    `--config` must point AT the settings folder itself (the one containing providers.json),
    not at the role root. Cline creates that folder at <role>/state/settings when you pass
    `--data-dir <role>/state`; <role>/data/settings is what the VS Code-era layout used. The
    old resolver checked only the latter two and fell back to the role ROOT, so Cline loaded
    no providers.json and every role answered "Unknown or disabled provider ...".
    """
    base = Path(base_dir)
    for cand in (base / "state" / "settings", base / "data" / "settings", base):
        if (cand / "providers.json").exists():
            return str(cand.resolve())
    return str((base / "state" / "settings").resolve())


def data_dir_for(base_dir: str) -> str:
    """The `--data-dir` that pairs with locate_settings_dir(base_dir)."""
    base = Path(base_dir)
    for cand in (base / "state", base / "data", base):
        if (cand / "settings" / "providers.json").exists():
            return str(cand.resolve())
    return str((base / "state").resolve())


def refresh_env(env_path: str, planner_model_id: str, worker_model_id: str) -> tuple[bool, list[str]]:
    """Update HETERO_PLANNER_MODEL / HETERO_WORKER_MODEL in the env file (append if missing)."""
    p = Path(env_path)
    if not p.exists():
        p.write_text("# heterogeneous orchestrator env\n", encoding="utf-8")
    text = p.read_text(encoding="utf-8")
    changed = False
    ensured: list[str] = []

    def set_key(pattern: str, value: str) -> None:
        nonlocal changed, text
        line = f'export {pattern}="{value}"\n'
        if re.search(rf"^\s*export\s+{re.escape(pattern)}=", text, flags=re.MULTILINE):
            new_text, n = re.subn(
                rf"^(export\s+{re.escape(pattern)}=).*", rf"\1'{value}'", text, count=1, flags=re.MULTILINE
            )
            if n:
                text = new_text
                changed = True
        else:
            text += line
            changed = True
        ensured.append(line.strip())

    set_key("HETERO_PLANNER_MODEL", planner_model_id)
    set_key("HETERO_WORKER_MODEL", worker_model_id)
    # The provider key must be a registered provider id, so pin it here too -- a stale
    # "strata-8080"/"lmstudio-1234" in the env file reproduces the original failure.
    set_key("HETERO_PLANNER_PROVIDER", PLANNER_KEY)
    set_key("HETERO_WORKER_PROVIDER", CODER_KEY)
    set_key("HETERO_PLANNER_URL", PLANNER_URL)
    set_key("HETERO_WORKER_URL", CODER_URL)
    if changed:
        p.write_text(text, encoding="utf-8")
    return changed, ensured


# Seeded best-guess ids; corrected automatically by hetero_setup when servers are up.
SEED_PLANNER_ID = "swift-1.5-iq3_s"
SEED_WORKER_ID = "qwen3.8-flash-next-coder-iq1_m"
