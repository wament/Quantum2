# DECISIONS — refactor1 OPERATOR DECISION SHEET

Each open decision has the context it needs and a `YOUR CALL:` line. Answers get
written back into the named manifest as `OPERATOR DECISION` before any leg runs, so
the coder records the operator's call instead of inventing one. **The whole sprint
is gated on approval (critiques.md rule 5): nothing runs until the operator signs

## RESOLUTIONS (2026-12-03, operator answered; written back into the manifests)
- **Q0 = a** — approve R1–R4 as scoped. (R5 approved via Q5=a; R6 added as the final
  comment-audit phase.)
- **Q1 = a** — `namespace textdraw`; `centeredText(..., anchor)` with `anchor ∈
  {Top, Center}` as two distinct behaviors. → PHASE_R1.md OPERATOR DECISION.
- **Q2 = a** — `drawSwatch` lives in TextDraw.hpp. → PHASE_R1.md.
- **Q3 = b** — split ALL the non-data-table mega-functions (not just 3). → PHASE_R4.md.
- **Q4 = a** — `worldSizeFrom` lands in PresentationLayout.hpp. → PHASE_R3.md.
- **Q5 = a** — APPROVED, run R5 last after R1–R4 green. → PHASE_R5.md.
- **Q6 = the proposed bar, ACCEPTED, plus a vision policy.** Operator: gate runtime
  observed 300–600s is the VISION segment, not the tests. Tests are essential and are
  NOT cut. The vision segment is OFF by default, run only when deliberately activated
  (it is for cosmetic / gameplay-action / visual-state checks only). RESOLVED: the
  launcher omits `--qa-vision` by default; activate with the 3rd arg `vision`. Measured
  gate cost after the prior fixes: launcher gates 0–5 ≈ 37s (the 96s Simulator
  convergence + 27-min bench are excluded from every gate; special testing runs them).
  → NEXT_STEPS.md "VISION-QA POLICY"; launcher VISION flag; PHASE_LEDGER.md.
- **NEW: R6 comment-audit sweep** (operator request) — a final phase that re-authors
  comments across the touched code, fresh + accurate + non-repeating, using full git
  history. Runs LAST, after R1–R5 amend the code. Manifest `PHASE_R6.md`; fresh-context
  brief `HANDOFF_COMMENT_AUDIT.md`.


off on the plan.**

## Q0 — APPROVE THE SPRINT? (the gate on everything)
The scan (FINDINGS.md) says the 3-sprint code is clean: 1 dead function, centralized
world-size/overlap/ASCII/chart abstractions, no stale chart code. The real wins are
narrow: F1 text boilerplate (big, safe), F2 mega-functions (medium), F3 world-size
guard (small), F4 dead code (tiny), F5 key dispatch (risky, opt-in).
YOUR CALL: (a) approve R1–R4 as scoped; (b) approve R1–R3 only (skip the riskier
R4); (c) approve R1 only (the one big win); (d) revise scope.
a

## Q1 — TextDraw namespace + anchor API (R1)
Proposed: `namespace textdraw`, `drawText(...)`, `centeredText(..., anchor)` with
`anchor ∈ {Top, Center}` kept as TWO distinct behaviors (top-anchor `setOrigin(x/2,0)`
for titles, center-anchor `setOrigin(x/2,y/2)` for centered text) because the two
existing helpers use those two conventions and merging them moves glyphs.
YOUR CALL: (a) accept as proposed; (b) different namespace name; (c) split into
`drawCenteredTop` / `drawCenteredMid` instead of an anchor enum.
a

## Q2 — drawSwatch home (R1)
`drawSwatch` (a filled RectangleShape) is used by StatsDashboard's legend. Put it in
TextDraw.hpp, or reuse an existing shape helper if one exists?
YOUR CALL: (a) TextDraw.hpp; (b) reuse an existing shape helper (coder names it).
a

## Q3 — R4 split depth (mega-functions)
Proposed: split the 3 highest-value (Simulator:113, SimLabSurface:431,
StatsDashboard:729); up to 6 if those land clean. Data tables (buildTable,
authoredControls) are NOT split.
YOUR CALL: (a) 3; (b) all 6; (c) skip R4 (leave long functions — they are tested).
b

## Q4 — R3 guard home
Proposed: `worldSizeFrom` lands in PresentationLayout.hpp (it owns the coordinate
rules). Not a new header for one 4-line function.
YOUR CALL: (a) PresentationLayout.hpp; (b) a new tiny header.
a

## Q5 — R5 key dispatch (OPT-IN, highest risk)
Table-driven dispatch for the SIMPLE keys in InputHandler:1928; guarded branches stay
code. Key handling is the most behavior-sensitive surface. Only run after R1–R4 green.
YOUR CALL: (a) yes, do R5 after R1–R4; (b) NO — leave the key chain as-is (default).
a

## Q6 — verification bar
Proposed bar per pass: build green + full suite green (≥860) + touched module's
tagged group green + net line delta recorded. R1/R4 also: visual checks for the
touched screen pixel-identical.
YOUR CALL: (a) accept; (b) add a stricter bar (name it).
I need more information regarding the how long gate checks take to complete. I have observed long run times (300-600sec) with the addition of the vision segment. Tests are essential, and I am not proposing cutting them to reduce our gate runtime. The vision segment is something I am willing to go without, and only run it when requested. The vision segment is only necessary for cosmetic changes and verifying gameplay actions and visual state transitions. We should omit the vision segment unless it is deliberately activated. 
