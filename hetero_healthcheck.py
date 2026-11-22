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
  7. the handoff paths are buildable by the code that builds them, and no `/`-on-a-str
     division on the handoff dir survives anywhere in the harness. A1a converted the dir
     from Path to str and left four of them in planner()/coder(); A1b died 26 s in, and no
     other check calls those functions.
  8. every harness module references only names it defines. `hetero_phase.py` shipped
     `os.environ[...]` with no `import os`; py_compile accepts it, the selftest imports the
     module without running that branch, and the driver died on the first execution.
  9. no PHASE_*.md carries an unfilled operator placeholder (FILL ME / <TBD> / <TODO>).
     Some decisions are the operator's words -- B2c's study label is an honesty label about
     revealing the dealer's hole card -- and hetero_phase.py runs this check in EVERY item's
     preflight, so an unfilled token blocks the launch instead of letting a model invent it.

Run hetero_setup.py first if the role configs are not yet populated.
"""
from __future__ import annotations

import ast
import builtins
import json
import re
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


def _handoff_div_sites(files: list[Path]) -> list[str]:
    """Every `SOME_HANDOFF_DIR / x` expression in the harness source.

    The handoff dir is a repo-relative str, so `/` on it is a TypeError at runtime -- and a
    runtime error that fires only inside planner()/coder(), which no C++ test, no selftest
    and no healthcheck calls. A1a shipped four of them and A1b died 26 seconds in; the
    static scan is the only check that sees all of them at once, before a round starts.

    Only the LEFTMOST leaf of a division chain matters: `Path(cwd) / HANDOFF_DIR /
    LEDGER_FILE` is safe (Path on the left, and that is why ledger() survived A1a),
    `HANDOFF_DIR / TASK_FILE` is not.
    """
    hits: list[str] = []
    for f in files:
        try:
            tree = ast.parse(f.read_text(encoding="utf-8"))
        except (OSError, SyntaxError) as exc:
            hits.append(f"{f.name}: unparseable ({type(exc).__name__})")
            continue
        for node in ast.walk(tree):
            if isinstance(node, ast.BinOp) and isinstance(node.op, ast.Div):
                left = node.left
                while isinstance(left, ast.BinOp) and isinstance(left.op, ast.Div):
                    left = left.left
                if isinstance(left, ast.Name) and left.id.endswith("HANDOFF_DIR"):
                    hits.append(f"{f.name}:{node.lineno}: `{left.id} / ...` -- `/` on a str")
    return hits


def _probe_handoff() -> bool:
    """The handoff paths must be buildable, by the code that builds them, BEFORE a round.

    A1a converted HANDOFF_DIR from Path to str -- deliberately, because every path
    hetero_metrics compares is repo-relative -- and left four `HANDOFF_DIR / X` expressions
    behind in hetero_orch.planner() and coder(). The A1b round died 26 seconds in on the
    FIRST LINE of planner(), with `unsupported operand type(s) for /: 'str' and 'str'`.
    Nothing caught it: the 461-test C++ suite never imports hetero_orch, hetero_selftest
    imports hetero_metrics, A1a's postcheck greps --help for a flag string, and A1a's
    DONE_WHEN probe called ledger() -- which builds its path as `Path(cwd) / HANDOFF_DIR`
    and so survived. One of the three handoff users was probed, and it was the one that
    worked. A probe that touches one of N call sites proves 1/N of the change.
    """
    d = H.handoff_dir()
    if not isinstance(d, str):
        print(f"[ !! ] handoff paths   handoff_dir() returned {type(d).__name__}, not str -- "
              f"every repo-relative comparison in hetero_metrics depends on a str")
        return False
    try:
        import hetero_orch as O
    except Exception as exc:  # noqa: BLE001
        print(f"[ !! ] handoff paths   importing hetero_orch failed "
              f"({type(exc).__name__}: {exc}) -- the round dies at dispatch")
        return False
    if O.HANDOFF_DIR != d:
        print(f"[ !! ] handoff paths   hetero_orch.HANDOFF_DIR = {O.HANDOFF_DIR!r} but "
              f"hetero_lib.handoff_dir() = {d!r} -- a round writes TASK.md into one "
              f"directory while measuring another")
        return False
    names = (O.TASK_FILE, O.RESULT_FILE, O.LEDGER_FILE, O.EVIDENCE_FILE)
    for n in names:
        p = H.handoff_path(n)
        if not isinstance(p, str) or not p.startswith(d + "/") or Path(p).name != n:
            print(f"[ !! ] handoff paths   handoff_path({n!r}) = {p!r} -- must be a str "
                  f"under {d!r} (this is the expression planner() and coder() build with)")
            return False
    sites = _handoff_div_sites(sorted(Path(__file__).resolve().parent.glob("hetero_*.py")))
    if sites:
        print(f"[ !! ] handoff paths   {len(sites)} `/`-on-a-str site(s) left in the harness "
              f"-- route them through hetero_lib.handoff_path():")
        for s in sites:
            print(f"       {s}")
        return False
    print(f"[ OK ] handoff paths    {d} -> {', '.join(names)}; all str, repo-relative, "
          f"no `/`-on-a-str left in the harness")
    return True


def _target_names(t: ast.AST) -> set[str]:
    """Names bound by an assignment target.

    `os.environ["K"] = v` binds NOTHING on `os`: the Subscript is the target, and `os` is
    loaded. Walking into Attribute/Subscript targets is what made the first version of this
    scanner score `os` as defined and wave the real bug through green.
    """
    out: set[str] = set()
    stack = [t]
    while stack:
        n = stack.pop()
        if isinstance(n, ast.Name):
            out.add(n.id)
        elif isinstance(n, ast.Attribute):
            continue                                   # obj.attr = v: obj pre-exists
        elif isinstance(n, ast.Subscript):
            stack.append(n.slice)                      # the index is a load, not a binding
        elif isinstance(n, (ast.Tuple, ast.List)):
            stack.extend(n.elts)
        elif isinstance(n, ast.Starred):
            stack.append(n.value)
    return out


def _bound_names(node: ast.AST, deep: bool) -> set[str]:
    """Names a node binds. `deep=False` scans only the node's own statement level."""
    out: set[str] = set()
    nodes = ast.walk(node) if deep else [node]
    for n in nodes:
        if isinstance(n, (ast.Import, ast.ImportFrom)):
            for a in n.names:
                if a.name != "*":
                    out.add(a.asname or a.name.split(".")[0])
        elif isinstance(n, (ast.FunctionDef, ast.AsyncFunctionDef, ast.ClassDef)):
            out.add(n.name)
            for p in list(n.args.posonlyargs) + list(n.args.args) + list(n.args.kwonlyargs) \
                    if isinstance(n, (ast.FunctionDef, ast.AsyncFunctionDef)) else []:
                out.add(p.arg)
            for extra in (getattr(n.args, "vararg", None), getattr(n.args, "kwarg", None)):
                if extra:
                    out.add(extra.arg)
        elif isinstance(n, ast.Lambda):
            for p in list(n.args.posonlyargs) + list(n.args.args) + list(n.args.kwonlyargs):
                out.add(p.arg)
            for extra in (n.args.vararg, n.args.kwarg):
                if extra:
                    out.add(extra.arg)
        elif isinstance(n, (ast.Assign, ast.AugAssign, ast.AnnAssign)):
            targets = n.targets if isinstance(n, ast.Assign) else [n.target]
            for t in targets:
                out |= _target_names(t)
        elif isinstance(n, ast.NamedExpr):                      # walrus
            out |= _target_names(n.target)
        elif isinstance(n, (ast.For, ast.AsyncFor, ast.comprehension)):
            out |= _target_names(n.target)
        elif isinstance(n, ast.With):
            for item in n.items:
                if item.optional_vars is not None:
                    out |= _target_names(item.optional_vars)
        elif isinstance(n, ast.ExceptHandler) and n.name:
            out.add(n.name)
        elif isinstance(n, (ast.Global, ast.Nonlocal)):
            out.update(n.names)
        elif isinstance(n, ast.MatchAs) and n.name:
            out.add(n.name)
        elif isinstance(n, ast.MatchStar) and n.name:
            out.add(n.name)
        elif isinstance(n, ast.MatchMapping) and n.rest:
            out.add(n.rest)
    return out


def _undefined_attr_roots(files: list[Path]) -> list[str]:
    """`X.attr` where `X` is never imported, assigned, passed or bound -- a latent NameError.

    `hetero_phase.py` shipped with `os.environ[...]` and no `import os`: the file is
    pathlib-only by design, so nothing else in it needed `os`, `py_compile` accepts the line,
    the selftest imports the module without running that branch, and the driver died at
    line 762 on the way into A3 -- the first time that line ever executed.

    This is the same class as the `/`-on-a-str probe above: a defect that is invisible until
    the one line that contains it runs. It lives here, in the gate the driver runs before
    every item, because /tmp scripts get cleaned up -- the scanner that would have caught
    this was a /tmp script, and it was gone when it was needed.
    """
    out: list[str] = []
    for f in files:
        try:
            tree = ast.parse(f.read_text(encoding="utf-8"))
        except (OSError, SyntaxError) as exc:
            out.append(f"{f.name}: cannot parse ({type(exc).__name__})")
            continue
        if any(a.name == "*" for n in ast.walk(tree)
               if isinstance(n, (ast.Import, ast.ImportFrom)) for a in n.names):
            continue                                   # star imports: names unknowable
        mod = set(dir(builtins)) | {n.id for n in ast.walk(tree)
                                    if isinstance(n, ast.Name) and isinstance(n.ctx, ast.Store)}
        for stmt in tree.body:
            mod |= _bound_names(stmt, deep=False)
        for fn in [n for n in ast.walk(tree)
                   if isinstance(n, (ast.FunctionDef, ast.AsyncFunctionDef, ast.Lambda))]:
            scope = mod | _bound_names(fn, deep=True)
            for n in ast.walk(fn):
                if isinstance(n, ast.Attribute) and isinstance(n.value, ast.Name):
                    root = n.value.id
                    if root not in scope:
                        out.append(f"{f.name}:{n.lineno}: `{root}.` is never imported, "
                                   f"assigned, passed or bound -- NameError when it runs")
        # Module-level statements too. hetero_selftest.py is a top-level script: a control
        # that calls `OV.configure(...)` with no `import ... as OV` is a NameError at the
        # top level, and a scan of function bodies alone waves it through -- which is what
        # this probe did on its first run against its own file.
        funcs = {id(n) for n in ast.walk(tree)
                 if isinstance(n, (ast.FunctionDef, ast.AsyncFunctionDef, ast.Lambda))}
        for stmt in tree.body:
            if id(stmt) in funcs:
                continue
            for n in ast.walk(stmt):
                if isinstance(n, ast.Attribute) and isinstance(n.value, ast.Name):
                    root = n.value.id
                    if root not in mod:
                        out.append(f"{f.name}:{n.lineno}: `{root}.` is never imported, "
                                   f"assigned, passed or bound -- NameError at module level")
    return sorted(set(out))


PLACEHOLDER_RE = re.compile(r"FILL ME|<TBD>|<TODO>|<<>")


def _probe_manifest_placeholders() -> bool:
    """A manifest carrying an unfilled OPERATOR placeholder must not launch.

    Some decisions are the operator's alone. B2c's study label is an HONESTY label -- a fork
    reveals the dealer's hole card -- and the card-drift caveat decides what the app tells a
    player about fate: `say so, or players read the second line as fate`. If the token ships
    unfilled, the planner invents the wording, the coder renders it verbatim, and the app
    says out loud what the operator never wrote.

    The token is grepped HERE because hetero_phase.py runs the healthcheck in EVERY item's
    preflight (`a round cannot start broken`), so this is a per-item gate AND a launch gate
    at once -- not a postcheck that fires an hour after the coder already invented it.
    """
    root = HERE / H.handoff_dir()
    hits: list[str] = []
    for mf in sorted(root.glob("PHASE_*.md")):
        # PHASE_LEDGER.md is append-only PROSE, not a manifest. Every time an operator fills a
        # token, the ledger entry that records the fill QUOTES that token -- so scanning the
        # ledger makes the gate block on the record of the fix. It bit exactly that way on
        # 2026-11-20: an entry reading "0 FILL ME tokens left" re-blocked a launch that had just
        # gone ALL GREEN. Ledger lines are skipped by name AND by the "- " entry prefix.
        if mf.name == "PHASE_LEDGER.md":
            continue
        try:
            text = mf.read_text(encoding="utf-8")
        except OSError:
            continue
        for n, line in enumerate(text.splitlines(), 1):
            stripped = line.strip()
            if stripped.startswith("- ") or stripped.startswith("# "):
                continue  # ledger / changelog prose, not a manifest assignment
            if PLACEHOLDER_RE.search(line):
                hits.append(f"{mf.name}:{n}: {stripped[:78]}")
    if hits:
        print(f"[ !! ] manifests       {len(hits)} unfilled operator placeholder(s) -- "
              f"these are the operator's words, not the model's:")
        for h in hits:
            print(f"       {h}")
        print("       fill them in, or delete the token -- no round starts against one")
        return False
    print("[ OK ] manifests       no unfilled operator placeholder in any PHASE_*.md")
    return True


def _probe_lint() -> bool:
    """Every hetero_*.py must reference only names it defines."""
    files = sorted(Path(__file__).resolve().parent.glob("hetero_*.py"))
    bad = _undefined_attr_roots(files)
    if bad:
        print(f"[ !! ] lint            {len(bad)} undefined reference(s) in "
              f"{len(files)} harness modules:")
        for b in bad:
            print(f"       {b}")
        return False
    print(f"[ OK ] lint            {len(files)} harness modules scanned; no undefined "
          f"module/attribute references (the latent-NameError class)")
    return True


# name -> byte budget. A harness document that outgrows its readers kills law 1: "never
# trust a claim, re-measure" is worthless when the record of the claim costs 44k tokens to
# open. Measured 2026-11-22 from the rounds' own METRICS.jsonl: LEDGER.md 175,748 B opened
# 148,679 B across 2 rounds; NEXT_STEPS.md 79,128 B opened in 18 of 27 rounds = 530,815 B.
# The budgets below are the ceilings set by the 2026-11-22 compaction and split. This probe
# is what stops them regrowing -- a budget with no probe is a comment.
DOC_BUDGETS = {
    ".summaries/0.5/LEDGER.md": 40_000,
    ".summaries/0.5/PHASE_LEDGER.md": 40_000,
    ".summaries/0.5/NEXT_STEPS.md": 32_000,
}


def _probe_doc_budget() -> bool:
    """No harness record may outgrow the readers who have to open it."""
    over = []
    for rel, budget in sorted(DOC_BUDGETS.items()):
        p = HERE / rel
        if not p.is_file():
            continue
        size = p.stat().st_size
        if size > budget:
            over.append((rel, size, budget))
    if over:
        print(f"[ !! ] doc budget      {len(over)} record(s) over budget -- a claim nobody "
              f"can afford to re-measure is a claim nobody can trust:")
        for rel, size, budget in over:
            arch = rel.rsplit(".", 1)[0] + ".archive.md"
            if rel.endswith("LEDGER.md"):
                tool = (f"python3 hetero_compact.py {rel}\n"
                        f"           (MOVES the oldest entries to {arch}, verifies the archive "
                        f"before shortening, keeps the newest verbatim, leaves one index line "
                        f"per archived run)")
            else:
                tool = (f"split it: move completed sections to {arch}, verify the union is "
                        f"lossless, leave one index line per section")
            print(f"       {rel}  {size:,} B > {budget:,} B  ({size//4:,} tok est)")
            print(f"           fix: {tool}")
        return False
    tot = sum((HERE / r).stat().st_size for r in DOC_BUDGETS if (HERE / r).is_file())
    print(f"[ OK ] doc budget      {len(DOC_BUDGETS)} records within budget "
          f"({tot:,} B total, ~{tot//4:,} tok)")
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
    h_ok = _probe_handoff()

    print()
    ph_ok = _probe_manifest_placeholders()

    print()
    lint_ok = _probe_lint()

    print()
    doc_ok = _probe_doc_budget()

    print()
    if all([cli_ok, p_ok, c_ok, r_ok, cr_ok, pc_ok, cc_ok, ig_ok, m_ok, h_ok, ph_ok,
            lint_ok, doc_ok]):
        print("[healthcheck] ALL GREEN — safe to launch the orchestrator.")
        return 0
    print("[healthcheck] BLOCKED — fix the items above before running hetero_orch.py.")
    return 1


if __name__ == "__main__":
    sys.exit(main())
