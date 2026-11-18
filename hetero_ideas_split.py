#!/usr/bin/env python3
"""Split .summaries/0.4/IDEAS.md into one file per idea, under .summaries/0.5/ideas/.

WHY. IDEAS.md is 137,464 chars = ~34.4k tokens. A round that builds idea #3 needs idea #3,
and today it pays 34.4k tokens to get it -- 57% of the coder's 60.7k usable window, spent
before it reads a line of code. The first A1 round died at exactly this wall (it read
56.8k tokens of declared scope and wrote nothing), so the fix is not a bigger window: it is
a smaller unit of reading.

WHAT IT DOES. Splits on the `## ` headings. Each idea becomes `NN-slug.md`; the shared
sections (the rules every idea inherits, the build order, the verified reference table, the
open decisions) become `_name.md` so they sort apart from the ideas. Every file carries a
provenance header: the source file, the section heading, the HEAD it was split at, and a
pointer to `_rules.md`, because an idea read without the eight inherited rules is an idea
built wrong.

IT IS A MIRROR, NOT A REPLACEMENT. `.summaries/0.4/IDEAS.md` stays the archive and stays
byte-identical: the split is generated from it, and `--check` re-derives and compares. A8
owns edits to the 0.4 table; the 0.5 split is regenerated after that lands.

Usage
  ./hetero_ideas_split.py                 # write .summaries/0.5/ideas/
  ./hetero_ideas_split.py --dry-run       # show the plan and the sizes, write nothing
  ./hetero_ideas_split.py --force         # rewrite an existing folder
  ./hetero_ideas_split.py --check         # verify the mirror still matches the source
"""
from __future__ import annotations

import argparse
import os
import re
import subprocess
import sys
from datetime import datetime, timezone
from pathlib import Path

SRC_DEFAULT = Path(".summaries") / "0.4" / "IDEAS.md"
OUT_DEFAULT = Path(".summaries") / "0.5" / "ideas"

# `## <heading>` -> filename. Ideas get NN-slug; shared sections get a leading underscore so
# they sort apart from the ideas and read as reference, not as work.
IDEA_RE = re.compile(r"^##\s+(\d+)\.\s+(.*)$")
SHARED = {
    "The one-paragraph version": "_one-paragraph.md",
    "The rules every idea inherits": "_rules.md",
    "Ideas the seed makes possible": "_seed-ideas.md",
    "Runners-up": "_runners-up.md",
    "Deliberately not proposed": "_not-proposed.md",
    "Build order": "_build-order.md",
    "If you only build three": "_build-order.md",
    "The pattern worth noticing": "_build-order.md",
    "Verified reference table": "_reference-table.md",
    "Open decisions": "_open-decisions.md",
}


def slug(title: str) -> str:
    s = re.sub(r"[^a-z0-9]+", "-", title.lower()).strip("-")
    return re.sub(r"-{2,}", "-", s)[:42]


def source_sha(repo: str, src: Path) -> str:
    """The last commit that touched the SOURCE file -- not the repo HEAD.

    The first version stamped the HEAD at split time, and committing the split moved HEAD,
    so --check reported every file STALE seconds after it was written. A check that fires on
    an unrelated commit is a check that gets ignored. This one goes stale only when the
    source itself moves, which is the thing it claims to detect.
    """
    rel = os.path.relpath(src, repo)
    out = subprocess.run(["git", "-C", repo, "log", "-1", "--format=%h", "--", rel],
                         text=True, capture_output=True)
    return out.stdout.strip() or "uncommitted"


def split_sections(text: str) -> tuple[str, list[tuple[str, str]]]:
    """(preamble, [(heading, body)]) -- the preamble is everything before the first `## `."""
    parts = re.split(r"(?m)^##[ \t]+", text)
    preamble = parts[0]
    out: list[tuple[str, str]] = []
    for p in parts[1:]:
        head, _, body = p.partition("\n")
        out.append((head.strip(), body))
    return preamble, out


def target_name(heading: str) -> str:
    m = IDEA_RE.match("## " + heading)
    if m:
        return f"{int(m.group(1)):02d}-{slug(m.group(2))}.md"
    for key, name in SHARED.items():
        if heading.lower().startswith(key.lower()):
            return name
    return f"misc-{slug(heading)}.md"


def provenance(heading: str, src: Path, sha: str, chars: int) -> str:
    # NO generation date AND NO commit stamp in the header.
    #
    # The date: the first version stamped strftime('%Y-%m-%d'), which made the mirror
    # un-re-runnable. A8b edited IDEAS.md, obeyed the header's own instruction ("re-run the
    # split"), and --force dirtied all 19 mirror files with a one-character date change;
    # scope_respected then scored 19 out-of-scope edits.
    #
    # The commit stamp: `--check` re-derives the mirror and compares BYTES, which is the right
    # design -- it detects exactly what it claims. Embedding `git log -1 -- IDEAS.md` in the
    # header made the mirror's bytes depend on GIT HISTORY rather than on the source, so
    # committing IDEAS.md marked all 19 files STALE seconds after they were written, including
    # the ones whose content had not moved. A derived artifact's bytes must be a function of
    # its source and nothing else. `sha` stays in the signature (callers pass it) and is
    # recoverable from git; it is not written into the artifact.
    return ("<!--\n"
            f"  Split from {src} at section '## {heading}'.\n"
            f"  Generated by hetero_ideas_split.py from that source; {chars} chars "
            f"(~{chars // 4} tokens).\n"
            "  Read _rules.md alongside this file: the eight rules every idea inherits are\n"
            "  properties of the current tree, not preferences.\n"
            f"  Do not edit this mirror: edit {src} and re-run the split.\n-->\n\n")


def build(src: Path, repo: str) -> dict[str, str]:
    """Every output file, keyed by name. Sections sharing a target are concatenated in order."""
    text = src.read_text(encoding="utf-8")
    preamble, sections = split_sections(text)
    sha = source_sha(repo, src)
    files: dict[str, list[str]] = {}
    for heading, body in sections:
        name = target_name(heading)
        files.setdefault(name, []).append(
            provenance(heading, src, sha, len(body)) + f"## {heading}\n" + body)
    index = ["# IDEAS, split one file per idea\n\n",
             preamble.strip() + "\n\n",
             f"Generated from `{src}` (source at `{sha}`) by `hetero_ideas_split.py`. The 0.4 file is\n"
             "the archive: edit it, re-run the split, never edit these mirrors. `--check` re-derives\n"
             "the split and compares it against what is on disk.\n\n",
             "**Read `_rules.md` alongside any idea file** -- the eight rules every idea inherits are\n"
             "properties of the current tree, not preferences.\n\n",
             "| File | chars | ~tokens |\n|---|---:|---:|\n"]
    for name in sorted(files):
        joined = "".join(files[name])
        index.append(f"| `{name}` | {len(joined):,} | ~{len(joined) // 4:,} |\n")
    index.append("\nEach idea file is self-contained apart from `_rules.md`.\n")
    files["README.md"] = ["".join(index)]
    return {name: "".join(parts) for name, parts in files.items()}


def main() -> int:
    ap = argparse.ArgumentParser(description="Split IDEAS.md into one file per idea.")
    ap.add_argument("--source", default=str(SRC_DEFAULT))
    ap.add_argument("--out", default=str(OUT_DEFAULT))
    ap.add_argument("--repo", default=".")
    ap.add_argument("--dry-run", action="store_true")
    ap.add_argument("--force", action="store_true")
    ap.add_argument("--check", action="store_true",
                    help="re-derive and compare against what is on disk; write nothing")
    args = ap.parse_args()

    repo = str(Path(args.repo).resolve())
    src = Path(args.source)
    if not src.is_absolute():
        src = Path(repo) / src
    out = Path(args.out)
    if not out.is_absolute():
        out = Path(repo) / out
    if not src.exists():
        print(f"[ideas] source not found: {src}")
        return 1

    files = build(src, repo)
    src_chars = len(src.read_text(encoding="utf-8"))
    ideas = {k: v for k, v in files.items()
             if not k.startswith("_") and k != "README.md"}
    big = max(ideas.items(), key=lambda kv: len(kv[1])) if ideas else ("-", "")
    body_chars = sum(len(t) for n, t in files.items() if n != "README.md")

    print(f"[ideas] source : {src}  ({src_chars:,} chars, ~{src_chars // 4:,} tokens)")
    print(f"[ideas] out    : {out}")
    print(f"[ideas] files  : {len(files)}  |  bodies {body_chars:,} chars vs source {src_chars:,}"
          f"  (delta {src_chars - body_chars:,} = provenance headers + README)")
    print(f"[ideas] largest idea file: {big[0]}  {len(big[1]):,} chars (~{len(big[1]) // 4:,} tok)")
    for name in sorted(files):
        print(f"         {name:<36} {len(files[name]):>7,} chars  ~{len(files[name]) // 4:>6,} tok")

    if args.check:
        stale = [n for n, t in files.items()
                 if not (out / n).exists() or (out / n).read_text(encoding="utf-8") != t]
        print(f"[ideas] check  : {'STALE: ' + ', '.join(stale) if stale else 'mirror matches the source'}")
        return 1 if stale else 0

    if args.dry_run:
        print("[ideas] --dry-run: nothing written")
        return 0

    if out.exists() and any(out.glob("*.md")) and not args.force:
        print(f"[ideas] {out} already holds markdown -- pass --force to rewrite it")
        return 1
    out.mkdir(parents=True, exist_ok=True)
    for name, text in files.items():
        (out / name).write_text(text, encoding="utf-8")
    print(f"[ideas] wrote {len(files)} files to {out}")
    return 0


if __name__ == "__main__":
    sys.exit(main())

