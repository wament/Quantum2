# IDEAS, split one file per idea

# IDEAS — Blackjack2 (feature backlog, **not committed**)

**Status: a menu, and — since 2026-11-13 — a scheduled one.** The ideas marked in the **0.5 slate** column are
sequenced (see **Build order**); the rest are propositions, not committed, and are not part of any defect plan. This
is still the **source of truth** for the feature ideas under consideration. Read `CONTEXT.md` for the state of the
code these would build on, and `NEXT_STEPS.md` for what is actually scheduled, phase by phase.

**Citations.** The Verified reference table below was re-audited row by row at HEAD `19a32c5` (suite 461), applied by A8b — see `.summaries/0.5/EVIDENCE.md` §A8a/§A8b; naming the function beats naming the line. The audit point was `7fd9e4b`. A
citation in these documents has a **half-life of one feature** — prefer naming the function over the line, and
re-verify before building on any of them. §Verified reference table is where that drift shows up.

**Built already, and one entry shelved.** **#4** ships **both** halves that are buildable — the **shoe code**
(codec, import, surface) and the **Daily's one-and-done screens** (the gate, the summary, the copy buttons, the
past-dailies list, the replay from it, and the shoe-record share). **#6 is SHELVED (2026-11-13)** — the whole entry,
**including the Progress tab that shipped with it**, on the user's read that the charts do not convey anything:
see #6 in place for the evidence and what it leaves behind.

**Round scope, set 2026-11-13 (the 0.5 slate), re-sequenced the same day.**

- **#4 is BUILT (2026-11-13, all four milestones, plus milestone 4a).** **#6 is SHELVED**, so the slate's next item
  is **#3 Leak Report**. The chart hit-test layer that was "second up" is shelved with the entry.
- **#1, #2 and #3 are approved**, and are **one at a time** — each is large enough to be its own round, with its own
  `NEXT_STEPS.md` section, its own commits and its own verification. Two of them in one pass is not "efficient", it is
  an untestable merge.
- **#7 and #8 are re-scoped** (see their entries): #7 becomes **Achievements *and* Challenges** — the existing twelve
  achievements stay exactly as they are, and challenges are the *other* kind of thing; #8 becomes the **Practice
  Tool**, a rename of the strategy trainer plus a "what do you want to practise" chooser.
- **#5, #9 and #10 are postponed** — kept on the list with their design intact, not scheduled, and **nothing may be
  built "for" them** (no `BetPolicy` extraction ahead of #2, no shared-shoe plumbing ahead of #9, no tutorial hooks
  ahead of #10). **And #9's live half is dead, not postponed (2026-11-13):** no ghost seat and no race strip beside
  the felt during play — a shoe is a function of the actions taken on it, so two diverging lines are two different
  shoes. Comparison is **post-hoc: two replays side by side** (see #4's comparison half and decision #13).

---

Generated from `/home/william-ament/Documents/Quantum2/.summaries/0.4/IDEAS.md` (source at `8f43ca6`) by `hetero_ideas_split.py`. The 0.4 file is
the archive: edit it, re-run the split, never edit these mirrors. `--check` re-derives
the split and compares it against what is on disk.

**Read `_rules.md` alongside any idea file** -- the eight rules every idea inherits are
properties of the current tree, not preferences.

| File | chars | ~tokens |
|---|---:|---:|
| `01-decision-fork-what-would-have-happened.md` | 7,081 | ~1,770 |
| `02-the-simulation-lab-monte-carlo.md` | 7,487 | ~1,871 |
| `03-leak-report-pricing-your-mistakes-in-dolla.md` | 6,176 | ~1,544 |
| `04-shoe-codes-daily-challenge.md` | 26,037 | ~6,509 |
| `05-bet-spread-designer.md` | 5,555 | ~1,388 |
| `06-bankroll-chart-tab-shelved-2026-11-13-the-.md` | 9,988 | ~2,497 |
| `07-achievements-and-challenges.md` | 15,694 | ~3,923 |
| `08-practice-tool-counting-or-basic-strategy.md` | 11,442 | ~2,860 |
| `09-ghost-rival.md` | 9,802 | ~2,450 |
| `10-onboarding-campaign.md` | 6,129 | ~1,532 |
| `_build-order.md` | 6,817 | ~1,704 |
| `_not-proposed.md` | 1,538 | ~384 |
| `_one-paragraph.md` | 2,648 | ~662 |
| `_open-decisions.md` | 10,431 | ~2,607 |
| `_reference-table.md` | 7,386 | ~1,846 |
| `_rules.md` | 6,371 | ~1,592 |
| `_runners-up.md` | 1,751 | ~437 |
| `_seed-ideas.md` | 1,885 | ~471 |

Each idea file is self-contained apart from `_rules.md`.
