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
 10. every `DRIVER: verify` row is backed by a recorded landing -- a DONE verdict, a commit,
     or a gated funded round in that slate's own PHASE_METRICS.jsonl. The marker tells the
     driver to run ZERO agent legs, so a marker with no landing behind it silently deletes
     the slate: the 0.8 slate shipped all 21 manifests carrying it, `--go ALL` spent 16 s
     and dispatched nothing, and every launch gate called that green (gate 4's rule-0
     control printed "no UNBUILT item in the slate"; live_blocks() skips verify blocks, so
     gate 1 measured 0.8's READ_BUDGET claims not at all).

Run hetero_setup.py first if the role configs are not yet populated.
"""
from __future__ import annotations

import ast
import builtins
import json
import re
import subprocess
import sys
from pathlib import Path

import hetero_lib as H

# HERE is the REPO ROOT for this module: every use below is a repo-root path (.clineignore,
# the handoff dir, `cwd=` for git, DOC_BUDGETS rel paths, the .summaries manifest glob, and
# the paths POSTCHECKs resolve). The harness moved to hetero/lib/ on 2026-11-26, so the
# module's own directory is NOT the repo -- LIB is, and only the harness-source scans use it.
HERE = Path(__file__).resolve().parents[2]
LIB = Path(__file__).resolve().parent


def _probe_server(url: str, label: str, model_seed: str) -> bool:
    try:
        _, ids = H.fetch_models(url)
    except Exception as exc:  # noqa: BLE001
        # THREE states, not two. An EMPTY /models listing means the server is answering and
        # its engine is UNLOADED -- the designed steady state under the layer split, where
        # two models spanning both cards cannot both be resident and --idle-unload hands the
        # idle server's VRAM back. The first request loads it (the before_load hook unloads
        # the peer first). A DEAD server must still block, so the verdict comes from asking
        # the narrow question -- is the process serving HTTP? -- not from the id list.
        if H.server_answering(url):
            print(f"[ OK ] {label:<18} {url}  IDLE -- engine UNLOADED, server answering. "
                  f"The first request loads it (peer unload + load: tens of seconds).")
            print(f"       seeded id {model_seed!r} will be served once loaded.")
            return True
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


def _probe_context(label: str, url: str, model_id: str) -> tuple[bool, int]:
    n_ctx, room, ok, note = H.context_headroom(url, model_id)
    print(f"[{'OK' if ok else '!!'} ] {label:<18} n_ctx={n_ctx}  {note}")
    return ok, int(n_ctx or 0)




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
    sites = _handoff_div_sites(sorted(LIB.glob("hetero_*.py")))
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
            # `n.args` EXISTS ONLY on a function. This branch matches ClassDef too, and
            # line 259 already guards; line 262 did not, so the lint probe CRASHED
            # (`'ClassDef' object has no attribute 'args'`) on any module with a class
            # nested inside a function -- which is what control (ll) writes. Measured
            # 2026-11-23: the probe that exists to catch the latent-NameError class died
            # with one of its own, and a crashed probe is a blocked launch with no
            # diagnosis. Guard the whole function-only block, do not patch one line.
            if isinstance(n, (ast.FunctionDef, ast.AsyncFunctionDef)):
                for p in list(n.args.posonlyargs) + list(n.args.args) + list(n.args.kwonlyargs):
                    out.add(p.arg)
                for extra in (n.args.vararg, n.args.kwarg):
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
    files = sorted(LIB.glob("hetero_*.py"))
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


# A selftest fixture that outlived its run. `hetero_selftest.py` writes a synthetic file
# into the tree, and `_fixture_undo(PERMANENT)` at the end of a COMPLETED run deletes it.
# A run that is KILLED never reaches that line, so the synthetic file stays in the tree --
# measured 2026-11-23: `.summaries/0.4/pre_dirty_probe.md` (56 B, content exactly the
# marker) sat untracked in the ARCHIVE dir. The driver's preflight then halts every item
# with `tree is not clean at this item's start: .summaries/0.4/pre_dirty_probe.md`, and the
# operator is sent to hunt a mystery file that the harness made. It is also trap 17's dir:
# 0.4 is the archive, kept byte-identical, so a harness artifact has no business there.
# The marker is duplicated here on purpose (importing hetero_selftest runs it); control (mm)
# locks the two strings equal, so the probe cannot silently stop matching.
SELFTEST_MARKER = "synthetic selftest fixture -- not a real round's output\n"


def _probe_fixture_leak() -> bool:
    """A selftest fixture left behind by a killed run is dirt the launch will halt on."""
    try:
        out = subprocess.run(["git", "status", "--porcelain", "--untracked-files=all"],
                             cwd=str(HERE), capture_output=True, text=True,
                             timeout=60).stdout
    except (OSError, subprocess.SubprocessError):
        return True                      # cannot enumerate: do not invent a failure
    leaked = []
    for line in out.splitlines():
        if not line.startswith("?? "):
            continue
        rel = line[3:].strip().strip('"')
        p = HERE / rel
        try:
            if p.is_file() and p.stat().st_size <= 4096 \
                    and p.read_text(encoding="utf-8") == SELFTEST_MARKER:
                leaked.append(rel)
        except (OSError, UnicodeDecodeError):
            continue
    if leaked:
        print(f"[ !! ] fixture leak     {len(leaked)} selftest fixture(s) left in the tree by "
              f"a KILLED run -- the driver's clean-tree gate will halt every item on them:")
        for rel in leaked:
            print(f"       {rel}")
        print(f"           fix: rm -f {' '.join(leaked)}")
        print("           (the content is the selftest's own synthetic marker, so this is not "
              "work and not the coder's; a COMPLETED selftest deletes these itself)")
        return False
    print("[ OK ] fixture leak   no selftest fixture left in the tree")
    return True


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
                tool = (f"python3 hetero/lib/hetero_compact.py {rel}\n"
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


# --------------------------------------------------------------------------
# READ_BUDGET honesty. A manifest's READ_BUDGET is the coder's map of what a file
# costs, and the coder trusts it: it decides what to open whole, what to read by
# range, and what never to open. The numbers are transcribed once, by the planner,
# and NOTHING re-measures them -- so they rot the moment any item lands.
#
# Measured 2026-11-23 on the shipped 0.6 slate, four claims were already false:
#   * `include/nlohmann/json.hpp (56k)` in TEN manifests. It is 229,993 tok --
#     4x the label, and LARGER THAN THE CODER'S WHOLE WINDOW (131,072). A coder
#     told "56k in a 126k window" may reasonably conclude opening it is survivable.
#     It is not: the request dies with HTTP 400, the exact failure CONTEXT.md is
#     hard-banned for. The ban is in every manifest; only the number is wrong.
#   * `src/Game.cpp (16,703)` in C1b and C1d. That is include/Game.hpp's size
#     (16,697) -- the header's number copied onto the .cpp, which is 26,860.
#   * `include/PresentationLayout.hpp (4,047)` in SIX manifests. C1a landed
#     `leakLayout` into that file; it is now 5,771.
#   * `tests/test_leak_report.cpp (2,197)` in C1a and C1b. C1a created that file
#     and it is now 4,915.
# The last two are the general rule: an item that lands GROWS a file, and every
# later manifest that quotes that file's size is now under-billing. So the fix is
# not a re-measure -- a re-measure rots the same way. The fix is this probe.
RB_TOLERANCE = 0.15
RB_CLAIM_RE = re.compile(
    r"([\w./+-]+\.(?:hpp|cpp|h|cc|cxx|md|py|txt|json|cmake|sh))\s*"
    r"(?:whole|BY RANGE ONLY|by range only)?\s*"
    r"(?:\(file\s*|\()\s*~?([\d,]+)\s*([kKmM]?)\s*(?:tok\)?|tok\s*\)|\))")


def _read_budget_claims(text: str) -> list[tuple[str, int]]:
    """(path, claimed tokens) for every size a manifest quotes for a real file."""
    out: list[tuple[str, int]] = []
    for m in RB_CLAIM_RE.finditer(text):
        path, num, suffix = m.group(1), m.group(2).replace(",", ""), m.group(3).lower()
        val = int(num) * (1000 if suffix == "k" else 1000 * 1000 if suffix == "m" else 1)
        out.append((path, val))
    return out


DRIVER_RE = re.compile(r"^DRIVER:\s*(\w+)", re.M)
STATUS_RE = re.compile(r"^STATUS:\s*(\w+)", re.M)
STEP0_RE = re.compile(r"(?ms)^```step0[ \t]*\n(.*?)^```[ \t]*$")


def live_blocks(man: Path) -> list[str]:
    """The step0 blocks in a manifest that will DISPATCH a coder.

    A `DRIVER: verify` row re-measures postchecks and never runs a leg, and a
    `STATUS: landed` row short-circuits to DONE (traps 4/5) -- in both cases the
    READ_BUDGET is history, not a plan. Blocking a launch over a number in a
    landed manifest is trap 18's family: a gate firing on a record it cannot act
    on. Measured 2026-11-23: the 0.5 slate's landed manifests over-bill by 2.8-4x
    (numbers from before the 0.5 refactors shrank those files); the 0.6 slate's
    live items under-bill, which is the dangerous direction.
    """
    out = []
    for b in STEP0_RE.findall(man.read_text(encoding="utf-8")):
        d = DRIVER_RE.search(b)
        s = STATUS_RE.search(b)
        if d and d.group(1).lower() == "verify":
            continue
        if s and s.group(1).lower() == "landed":
            continue
        out.append(b)
    return out


def _probe_read_budget(coder_window: int | None = None,
                       manifests: list[Path] | None = None,
                       scope_note: str = "") -> bool:
    """Every READ_BUDGET size in every LIVE manifest must match the file on disk.

    `coder_window` is the LIVE n_ctx, passed in from main()'s ctx probe. It is a
    parameter, not a constant read inside: the brief's own rule is that a prompt --
    and a probe -- must never hard-code the window, because a prompt that hard-coded
    the old 65,536 window made the planner budget HALF the coder's room.

    `manifests` is the BLOCKING scope. The driver's per-item preflight passes the item's
    OWN manifest, because an item that LANDS rots every later manifest quoting a file it
    grew (trap 40) and the whole slate is not accountable for one manifest's stale quote:
    measured 2026-11-23, C1b landed `055c3cd` growing tests/test_leak_report.cpp
    4,915 -> 8,132 tok, PHASE_C1b.md still claimed 4,915, the probe blocked, and
    **10 items x 2 passes died at PREFLIGHT in ~1 s each** on `hetero_healthcheck.py
    exited 1`. Scoping keeps the block (under-billing is the dangerous direction) and
    aims it at the manifest the round will actually read.
    """
    if manifests is None:
        manifests = sorted((HERE / ".summaries").glob("0.*/PHASE_*.md"))
    window = int(coder_window) if coder_window else 131_072
    stale: list[tuple[str, str, int, int]] = []
    stale_over: list[tuple[str, str, int, int]] = []
    stale_hist: list[tuple[str, str, int, int]] = []
    missing: list[tuple[str, str]] = []
    checked = live_mans = 0
    for man in manifests:
        if not man.is_file():
            continue
        blocks = live_blocks(man)
        if blocks:
            live_mans += 1
        text = "\n".join(blocks) if blocks else man.read_text(encoding="utf-8")
        try:
            rel_man = str(man.relative_to(HERE))
        except ValueError:
            rel_man = str(man)
        for path, claimed in _read_budget_claims(text):
            p = HERE / path
            if not p.is_file():
                missing.append((rel_man, path))
                continue
            actual = len(p.read_text(encoding="utf-8", errors="replace")) // 4
            checked += 1
            if abs(actual - claimed) / max(actual, 1) > RB_TOLERANCE:
                # Severity by DIRECTION. Under-billed is the dangerous half: the coder
                # budgets less than the file costs, which is how B6b read 242,328 tok
                # (trap 27) and how a 230k-tok header billed at "56k" gets opened
                # against a 131k window. Over-billed wastes headroom and pushes the
                # coder to read-by-range when whole was affordable -- wasteful, not
                # dangerous, so it reports and does not block.
                rec = (rel_man, path, claimed, actual)
                if blocks and actual > claimed:
                    stale.append(rec)
                else:
                    (stale_over if blocks else stale_hist).append(rec)
    if not stale and not missing:
        notes = []
        if stale_over:
            notes.append(f"{len(stale_over)} over-billed (wastes headroom, does not block)")
        if stale_hist:
            notes.append(f"{len(stale_hist)} in landed/verify rows (no leg reads them)")
        hist = ("; " + "; ".join(notes) if notes else "")
        print(f"[ OK ] read budget     {checked} quoted sizes across {live_mans} live "
              f"manifests match the tree (tolerance {int(RB_TOLERANCE*100)}%){hist}{scope_note}")
        for rel_man, path, claimed, actual in sorted(
                stale_over + stale_hist, key=lambda s: -(s[2] - s[3]))[:6]:
            print(f"           {path}: claimed {claimed:,} > actual {actual:,} tok")
        return True
    if missing:
        print(f"[ !! ] read budget     {len(missing)} quoted path(s) are NOT in the tree "
              f"-- a coder told to open a path that is not there wastes a tool call, and "
              f"a NEVER-open ban on a phantom path bans nothing:")
        for rel_man, path in missing[:8]:
            print(f"       {rel_man}: {path}")
    if stale:
        by_path: dict[str, list] = {}
        for rel_man, path, claimed, actual in stale:
            by_path.setdefault((path, claimed, actual), []).append(rel_man)
        print(f"[ !! ] read budget     {len(stale)} quoted size(s) in LIVE manifests do "
              f"not match the tree -- the coder plans its read from these numbers{scope_note}:")
        for (path, claimed, actual), mans in sorted(
                by_path.items(), key=lambda kv: -(kv[0][2] - kv[0][1])):
            note = ""
            if actual > window >= claimed:
                note = (f"  << EXCEEDS THE CODER WINDOW ({window:,} tok): opening it dies "
                        f"with HTTP 400, the CONTEXT.md failure mode")
            elif actual > claimed:
                note = "  << under-billed: the coder budgets less than the file costs"
            print(f"       {path}  claimed {claimed:,} -> actual {actual:,} tok"
                  f" ({actual-claimed:+,}){note}")
            print(f"           quoted by: {', '.join(sorted(set(mans)))}")
        print("           fix: re-measure with `wc -c <path> / 4` and rewrite the claim. "
              "A file an earlier item grew must be re-quoted in EVERY manifest that names it.")
    if stale_hist:
        print(f"[ ok ] read budget     {len(stale_hist)} historical claim(s) in landed/"
              f"verify rows disagree -- report-only: no leg reads a verify row's READ_BUDGET")
    return False


def _scope_manifests(argv: list[str]) -> list[Path] | None:
    """The `--manifest PATH` values, repeated, as the read-budget probe's BLOCKING scope.

    Why this exists at all, measured 2026-11-23: C1b landed `055c3cd`, which grew
    `tests/test_leak_report.cpp` from 4,915 to 8,132 tok. PHASE_C1b.md still claimed
    4,915, the probe blocked, `preflight()` ran the healthcheck UNSCOPED, and
    **10 items x 2 passes died at PREFLIGHT in ~1 s each** -- 20 halts, 144,582 s of
    budget left idle, because one manifest's quote was 3,217 tok stale. An item that
    LANDS rots every later manifest quoting a file it grew (trap 40); the whole slate
    is not accountable for one manifest's quote, and the round only reads its own.
    Scoping keeps the block -- under-billing is the dangerous direction, and it is
    still red for the manifest being dispatched -- and aims it where it bites.
    """
    out: list[Path] = []
    it = iter(argv)
    for a in it:
        if a == "--manifest":
            v = next(it, None)
            if v:
                out.append(Path(v) if Path(v).is_absolute() else HERE / v)
        elif a.startswith("--manifest="):
            v = a.split("=", 1)[1]
            out.append(Path(v) if Path(v).is_absolute() else HERE / v)
    return out or None


# ---------------------------------------------------------------------------
# `DRIVER: verify` honesty.
#
# `DRIVER: verify` is a CLAIM, not a config: it asserts "this item's work is in
# history, so re-running its round would only burn an hour redoing it"
# (hetero_phase.py:2376). The driver honours the claim literally -- it runs ZERO
# agent legs, measures the item's postchecks, and scores DONE only if they are all
# green. A RED measure is reported as "REGRESSION in work already committed".
#
# Measured 2026-12-07 on the shipped 0.8 slate: all 21 manifests `PHASE_E0a.md` ..
# `PHASE_E6a.md` were committed carrying the marker (git blame: authored in at
# 50ab4e0 and f6baeac, NOT written by a rescue). `--go ALL` therefore dispatched
# nothing: 42 rows, 0 legs, 0 commits, 16 s of wall clock for a slate whose funded
# cost is 71.6-142.1 h, and 42 rows labelled REGRESSION on work that was never
# built -- the postchecks are authored `# RED TODAY` for exactly that reason.
# Every morning gate called it green: gate 4's rule-0 control printed "no UNBUILT
# item in the slate" because the audit classed all 21 as landed, and
# `live_blocks()` (above) skips verify blocks, so gate 1 measured 0.8's
# READ_BUDGET claims not at all.
#
# The hole is that nothing verifies the marker itself. This probe does, WITHOUT
# running a single postcheck: a verify row's proof is the record of the round that
# landed it. `PHASE_METRICS.jsonl` in the manifest's own dir is written by
# hetero_phase.py per round, so "verify-marked" with no DONE row, no commit and no
# funded round recorded for that item is a marker with no landing behind it.
# Signature of the 0.8 night: every row `verdict FAIL, commit None, secs 0.1-1.7`.
PHASE_METRICS_FILE = "PHASE_METRICS.jsonl"
REAL_ROUND_SECS = 300.0     # hetero_estimate's own floor: "< 300 s is the RESCUE
                            # path (checks already green, no code written), not a
                            # landed item" -- a DONE at 0.2 s certifies nothing.


def _phase_metrics_rows(man_dir: Path) -> list[dict]:
    """The recorded rounds for a manifest dir; [] when there is no record file."""
    p = man_dir / PHASE_METRICS_FILE
    if not p.is_file():
        return []
    rows = []
    for line in p.read_text(encoding="utf-8", errors="replace").splitlines():
        line = line.strip()
        if not line:
            continue
        try:
            rec = json.loads(line)
        except Exception:
            continue
        if isinstance(rec, dict):
            rows.append(rec)
    return rows


def _landed_proof(rows: list[dict]) -> str | None:
    """Why these recorded rounds DO prove the item landed; None when none of them do.

    A landed item leaves at least one of: a DONE verdict, a commit sha, or a funded
    round that passed its gate. The inverse is not taken as proof of absence -- an
    empty record is reported as "no record", never as "definitely not built".
    """
    for r in rows:
        if r.get("verdict") == "DONE":
            return f"DONE row at {r.get('ts')}"
        if r.get("commit"):
            return f"commit {str(r.get('commit'))[:12]} at {r.get('ts')}"
        gate, secs = r.get("gate"), r.get("secs")
        if gate and isinstance(secs, (int, float)) and secs >= REAL_ROUND_SECS:
            return f"gated funded round ({secs:,.0f} s) at {r.get('ts')}"
    return None


COMMIT_ITEM_RE = re.compile(r"[A-Z]\d+[a-z]?")


def _landed_commit_items() -> set[str]:
    """Item ids the git history names in a commit's `type(scope)` PREFIX.

    The harness commits a landed round with the manifest's own `COMMIT:` subject
    (`feat(0.7 D8a+D8b):`, `docs(0.5 A8a):`, `rescue(0.5 R5):` -- the rescue path
    at hetero_overnight.py:175) and its bookkeeping with `chore(...)`, whose prefix
    NEVER carries an item id: `chore(0.5): open the E0a phase -- PHASE_E0a.md and
    harness files` names E0a in its SUBJECT. Matching the whole subject would
    certify every unlanded item in the repo (345 chore commits do exactly that);
    the prefix is where the id means "this commit IS that item landing".

    This is the record-file gap for work landed off the queue: D8a/D8b burned 6.0 h
    of funded rounds that both scored FAIL (the leg died before the audit doc), the
    operator landed the code by hand as f5175ce, and the manifests were marked
    verify -- honest markers, invisible to PHASE_METRICS.jsonl. A8a the same, as
    docs(0.5 A8a).
    """
    try:
        out = subprocess.run(["git", "-C", str(HERE), "log", "--format=%s"],
                             capture_output=True, text=True, timeout=60).stdout
    except Exception:
        return set()
    ids: set[str] = set()
    for subject in out.splitlines():
        ids.update(COMMIT_ITEM_RE.findall(subject.split(":", 1)[0]))
    return ids


def _verify_marker_hits() -> tuple[list[str], int, int]:
    """(hits, verify rows checked, dirs with no record file) across every sprint slate."""
    hits, checked, unrecorded = [], 0, 0
    landed_ids = _landed_commit_items()
    for man_dir in sorted((HERE / ".summaries").iterdir()):
        if not man_dir.is_dir():
            continue
        manifests = [m for m in sorted(man_dir.glob("PHASE_*.md"))
                     if m.name != "PHASE_LEDGER.md"
                     and ".archive." not in m.name and ".superseded" not in m.name]
        if not manifests:
            continue
        rows_by_item: dict[str, list[dict]] = {}
        for r in _phase_metrics_rows(man_dir):
            item = str(r.get("item") or "")
            if item:
                rows_by_item.setdefault(item, []).append(r)
        have_record = (man_dir / PHASE_METRICS_FILE).is_file()
        if not have_record:
            unrecorded += 1
        for man in manifests:
            for block in STEP0_RE.findall(man.read_text(encoding="utf-8",
                                                        errors="replace")):
                drv = DRIVER_RE.search(block)
                if not drv or drv.group(1).lower() != "verify":
                    continue
                checked += 1
                if not have_record:
                    continue      # no record to consult: never fire on a dir we
                                  # cannot read (trap 18's family: a gate blocking
                                  # on a record it cannot act on)
                itm = re.search(r"^ITEM:\s*(\S+)", block, re.M)
                item = itm.group(1) if itm else man.stem.replace("PHASE_", "")
                mine = rows_by_item.get(item, [])
                if _landed_proof(mine) or item in landed_ids:
                    continue      # landed and recorded, OR landed by a commit the
                                  # record file never saw
                secs = [r.get("secs") for r in mine
                        if isinstance(r.get("secs"), (int, float))]
                tail = (f"{len(mine)} row(s) recorded, none DONE / committed / gated"
                        + (f", secs {min(secs):,.1f}-{max(secs):,.1f}" if secs else "")
                        if mine else "NO round ever recorded for this item")
                hits.append(f"{man.relative_to(HERE)}  {item}: claims LANDED -- {tail}")
    return hits, checked, unrecorded


def _probe_verify_markers_landed() -> bool:
    """Every `DRIVER: verify` row must be backed by a recorded landing."""
    hits, checked, unrecorded = _verify_marker_hits()
    if hits:
        print(f"[ !! ] verify rows      {len(hits)} of {checked} verify row(s) claim "
              f"landed work that no recorded round supports:")
        for h in hits:
            print(f"       {h}")
        print("       the marker means 'in history'. Delete the `DRIVER: verify` line to")
        print("       make the item a live round, or land it and let the driver mark it.")
        print("       (launch08 night A, 2026-12-07: 21 such markers = 0 legs, 42 FAIL, 16 s)")
        return False
    note = (f" ({unrecorded} slate dir(s) have no PHASE_METRICS.jsonl -- skipped)"
            if unrecorded else "")
    print(f"[ OK ] verify rows      {checked} verify row(s), every one backed by a "
          f"DONE / commit / gated round{note}")
    return True


def main(argv: list[str] | None = None) -> int:
    scope = _scope_manifests(list(sys.argv[1:] if argv is None else argv))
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
    pc_ok, p_ctx = _probe_context("Planner ctx", H.PLANNER_URL, p_model)
    cc_ok, c_ctx = _probe_context("Coder ctx", H.CODER_URL, c_model)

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
    fx_ok = _probe_fixture_leak()

    print()
    doc_ok = _probe_doc_budget()

    print()
    rb_ok = _probe_read_budget(coder_window=c_ctx, manifests=scope,
                               scope_note=(" (scoped to the dispatched manifest)" if scope else ""))

    print()
    vm_ok = _probe_verify_markers_landed()

    print()
    if all([cli_ok, p_ok, c_ok, r_ok, cr_ok, pc_ok, cc_ok, ig_ok, m_ok, h_ok, ph_ok,
            lint_ok, doc_ok, rb_ok, fx_ok, vm_ok]):
        print("[healthcheck] ALL GREEN — safe to launch the orchestrator.")
        return 0
    print("[healthcheck] BLOCKED — fix the items above before running hetero_orch.py.")
    return 1


if __name__ == "__main__":
    sys.exit(main())
