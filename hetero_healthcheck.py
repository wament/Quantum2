#!/usr/bin/env python3
"""Preflight gate for the heterogeneous orchestrator.

Exits 0 only when ALL of these hold, so it can guard a run:

    ./hetero_healthcheck.py && ./hetero_orch.py "<task>" ...

  1. a `clite`/`cline` binary is locatable (including from a non-login shell),
  2. BOTH Strata servers answer /models,
  3. each role's providers.json exists, parses, and uses a provider key Cline accepts,
  4. each role's context headroom (n_ctx minus Cline's ~4.8k system prompt) is workable,
  5. the handoff markdown that carries the round is readable by the agents (not .clineignore'd)
     -- the handoff dir is hetero_lib.handoff_dir() (default .summaries/0.5), NOT the 0.4 archive.
  6. hetero_metrics imports and exposes the measurement API (a broken checker otherwise
     surfaces only after the coder has run, with the round's work already in the tree).

Run hetero_setup.py first if the role configs are not yet populated.
"""
from __future__ import annotations

import json
import sys
from pathlib import Path

import hetero_lib as H

HERE = Path(__file__).resolve().parent


def _probe_server(url: str, label: str, model_seed: str) -> bool:
    try:
        _, ids = H.fetch_models(url)
    except Exception as exc:  # noqa: BLE001
        print(f"[ !! ] {label:<18} {url}  UNREACHABLE ({exc})")
        print(f"       start it, then re-run this check.")
        return False
    shown = ", ".join(ids[:5]) + ("…" if len(ids) > 5 else "")
    print(f"[ OK ] {label:<18} {url}  models: [{shown}]")
    if model_seed not in ids:
        print(f"       note: seeded id {model_seed!r} is not what this server serves; run hetero_setup.py")
    return True


def _probe_role(label: str, role_dir: str, key: str) -> bool:
    """Confirm the role's providers.json is present AND shaped so Cline will accept the key."""
    settings = Path(H.locate_settings_dir(role_dir))
    path = settings / "providers.json"
    if not path.exists():
        print(f"[ !! ] {label:<18} no providers.json at {path}  -- run ./hetero_setup.py")
        return False
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
    except json.JSONDecodeError as exc:
        print(f"[ !! ] {label:<18} {path} is not valid JSON ({exc})")
        return False
    inner = (data.get("providers") or {}).get(key, {}).get("settings") or {}
    if inner.get("provider") != H.PROVIDER_TYPE:
        print(f"[ !! ] {label:<18} provider type is {inner.get('provider')!r}, expected {H.PROVIDER_TYPE!r}")
        print(f"       Cline looks the KEY up in its provider registry; run ./hetero_setup.py to rewrite it.")
        return False
    if not inner.get("baseUrl"):
        print(f"[ !! ] {label:<18} providers.json has no baseUrl -- run ./hetero_setup.py")
        return False
    print(f"[ OK ] {label:<18} {path}  -P {key}  -m {inner.get('model')}  baseUrl={inner.get('baseUrl')}")
    return True


def _probe_context(label: str, url: str, model_id: str) -> bool:
    n_ctx, room, ok, note = H.context_headroom(url, model_id)
    print(f"[{'OK' if ok else '!!'} ] {label:<18} n_ctx={n_ctx}  {note}")
    return ok




def _probe_ignore() -> bool:
    """A blanket .summaries/ rule would blind both agents to the handoff files.

    The probe is against the RESOLVED handoff dir -- hetero_lib.handoff_dir(), the same
    value --handoff-dir takes -- not against a literal 0.4: the handoff moved, and a
    check that names a directory it never looks at can certify a round nobody can read.
    """
    ign = HERE / ".clineignore"
    if not ign.exists():
        return True
    lines = [l.strip() for l in ign.read_text(encoding="utf-8").splitlines()]
    handoff = H.handoff_dir()
    if f"{handoff}/" in lines or handoff in lines or ".summaries/" in lines or ".summaries" in lines:
        print(f"[ !! ] .clineignore excludes {handoff}/ -- the agents cannot read the"
              " handoff markdown there.")
        print("       Remove that rule (keep CONTEXT.md out via per-run prompts instead).")
        return False
    print(f"[ OK ] .clineignore does not hide {handoff}/")
    return True


def _model_for(role_dir: str, key: str, seed: str) -> str:
    settings = Path(H.locate_settings_dir(role_dir))
    path = settings / "providers.json"
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
        return ((data.get("providers") or {}).get(key, {}).get("settings") or {}).get("model") or seed
    except Exception:  # noqa: BLE001
        return seed


def _probe_metrics() -> bool:
    """The measurement layer must import BEFORE a round, not 20 minutes into one.

    hetero_orch.main() calls M.baseline() before dispatch and M.acceptance() after the
    coder has run: a syntax error in hetero_metrics is otherwise discovered only once the
    model time is already spent and the work is sitting unmeasured in the tree.
    """
    try:
        import hetero_metrics as M
    except Exception as exc:  # noqa: BLE001
        print(f"[ !! ] hetero_metrics   import failed ({type(exc).__name__}: {exc})")
        print("       the round will die after the coder runs -- fix this before launching.")
        return False
    missing = [n for n in ("baseline", "acceptance", "audit_reads", "build_dir_from_cmd",
                           "write_metrics", "summary_line") if not callable(getattr(M, n, None))]
    if missing:
        print(f"[ !! ] hetero_metrics   missing callable(s): {', '.join(missing)}")
        return False
    have = M.PROFILE.exists()
    print(f"[ OK ] hetero_metrics   baseline/acceptance/audit ready; "
          f"profile {'found' if have else 'ABSENT'}"
          + ("" if have else f" at {M.PROFILE} -- the md5 check will be soft"))
    return True


def main() -> int:
    cline = H.bootstrap_path()
    if cline is None:
        print("[ !! ] clite/cline binary not located (see hetero_setup.py for install paths).")
        cli_ok = False
    else:
        print(f"[ OK ] clite at {cline}  version={H.cline_version(cline)}")
        cli_ok = True

    print()
    p_ok = _probe_server(H.PLANNER_URL, "Planner (Strata)", H.SEED_PLANNER_ID)
    c_ok = _probe_server(H.CODER_URL, "Coder (Strata)", H.SEED_WORKER_ID)

    print()
    r_ok = _probe_role("Planner config", H.PLANNER_DIR, H.PLANNER_KEY)
    cr_ok = _probe_role("Coder config", H.CODER_DIR, H.CODER_KEY)

    print()
    p_model = _model_for(H.PLANNER_DIR, H.PLANNER_KEY, H.SEED_PLANNER_ID)
    c_model = _model_for(H.CODER_DIR, H.CODER_KEY, H.SEED_WORKER_ID)
    pc_ok = _probe_context("Planner ctx", H.PLANNER_URL, p_model)
    cc_ok = _probe_context("Coder ctx", H.CODER_URL, c_model)

    print()
    ig_ok = _probe_ignore()

    print()
    m_ok = _probe_metrics()

    print()
    if all([cli_ok, p_ok, c_ok, r_ok, cr_ok, pc_ok, cc_ok, ig_ok, m_ok]):
        print("[healthcheck] ALL GREEN — safe to launch the orchestrator.")
        return 0
    print("[healthcheck] BLOCKED — fix the items above before running hetero_orch.py.")
    return 1


if __name__ == "__main__":
    sys.exit(main())
