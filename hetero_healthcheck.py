#!/usr/bin/env python3
"""COMPATIBILITY SHIM -- the harness moved to hetero/lib/ on 2026-11-26.

Why this stub exists: the 0.6 manifests name `hetero_healthcheck.py` at the repo root 25 times,
in prose the coder reads and in POSTCHECK commands that get run verbatim. Moving the harness
without a stub sends a coder leg hunting for a file that is not there, mid-round, on its
read budget.

Why re-exec and not import-at-top: the real module resolves the REPO ROOT from its own file
and runs its own __main__ block, so only a re-exec gives the caller the real exit code,
stdout and repo anchoring.

Why the import branch matters: a shim that execs at import time would replace the importing
process. `python3 -c "import hetero_healthcheck"` from the repo root would exec the real module as
__main__ and destroy the caller. So exec only as __main__; when imported, load the real module
and re-export its names.

Delete this stub only when every reference to the old path is gone.
"""
import importlib.util
import os
import sys
from pathlib import Path

_TARGET = Path(__file__).resolve().parent / "hetero" / "lib" / "hetero_healthcheck.py"

if __name__ == "__main__":
    os.execv(sys.executable, [sys.executable, str(_TARGET), *sys.argv[1:]])

if not _TARGET.is_file():
    raise ImportError("hetero_healthcheck shim: the real module is missing: " + str(_TARGET))
# The real modules import their siblings (`import hetero_lib as H`) at import time, before any
# path setup of their own -- true when they run as a script, because the script dir is
# sys.path[0]. A spec-loaded import has no such dir on the path, so put it there first.
sys.path.insert(0, str(_TARGET.parent))
_spec = importlib.util.spec_from_file_location("hetero_healthcheck_real", _TARGET)
_real = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(_real)
globals().update({k: v for k, v in vars(_real).items() if not k.startswith("__")})
