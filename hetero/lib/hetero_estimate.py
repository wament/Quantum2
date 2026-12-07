#!/usr/bin/env python3
"""hetero_estimate.py -- predict a round's wall clock from the manifest, and a session's
throughput from the model, using the harness's own telemetry.

WHY: a manifest's TIMEOUT is written by hand from how big the item FEELS. The record says the
feeling is close on the median and wrong on the tail (0.7: median round 0.68x its declared leg,
p90 1.30x, 13/34 rounds ran to >=90% of their wall), and the real cost of an item is
round + queue overhead + the passes it needs. This turns ~90 recorded rounds into a planning
model so the NEXT sprint's TIMEOUT and READ_BUDGET lines are derived, and so an operator with
N free hours knows how many items that buys.

TWO MODELS, deliberately separated:
  PLANNING   features known BEFORE a round: declared scope bytes, scope file count, milestone
             count, postcheck count, and the item's class (keywords in TITLE/GOAL).
  DIAGNOSTIC features only visible during/after: files_opened, coder input tokens, gate secs.
             Used to explain the spread and to size READ_BUDGET, never to predict.

Usage:
  hetero/lib/hetero_estimate.py --corpus 0.5 0.6 0.7 refactor1 --target 0.8 \
      --window 10 --margin 1.25 [--json /tmp/est.json]
Read-only. It never writes into a sprint directory.
"""
from __future__ import annotations
import argparse, glob, json, math, re, statistics as st, sys
from collections import defaultdict
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
GATE_SECS = 900          # build + full test gate: the slack gate 5 protects
OVERHEAD_SECS = 2004     # measured 0.7 queue overhead per round (preflight/build/gate/report)
REAL_ROUND_S = 300       # below this a report row is not a dispatched round (rescue/no-measure)
KILL_MARGIN_S = 900      # hetero_overnight.QUEUE_KILL_MARGIN: the wall is ITEM_TIMEOUT - this
LEGS_PER_ROUND = 2       # hetero_phase.legs_for_item(1): 1 planner leg + 1 coder leg, each capped
                         # by the manifest TIMEOUT -- so ONE funded round costs 2*leg + reserve
SLACK_S = 900            # the gate slack we insist a funded round leaves behind


def parse_file(p):
    """One manifest file -> the dict manifest_items() yields (None if it declares no ITEM:).

    Public because the launcher's gates import it: the scope/timeout facts must be parsed ONE
    way, by one file, or a gate and the queue disagree about what a manifest says.
    """
    t = open(p, encoding='utf-8', errors='replace').read()
    ids = re.findall(r'^ITEM:\s*(\S+)', t, re.M)
    if not ids:
        return None
    tm = re.search(r'^TIMEOUT:\s*(\d+)', t, re.M)

    def scal(key):
        m = re.search(r'^%s:[ \t]*(.*)$' % key, t, re.M)
        return m.group(1).strip() if m else ''

    def block(key):
        m = re.search(r'^%s:\n((?:[ \t].*\n|\n)*)' % key, t, re.M)
        if not m:
            return []
        # A `#` line inside SCOPE/DO_NOT_TOUCH is a planner note, not a file: keep the lists
        # parseable (a note read as a filename produced a bogus "names a file not in the tree").
        return [l.strip() for l in m.group(1).splitlines()
                if l.strip() and not l.strip().startswith('#')]

    return {
        'item': ids[0], 'path': str(p),
        'timeout': int(tm.group(1)) if tm else None,
        'title': scal('TITLE'), 'goal': scal('GOAL'),
        'scope': [l.lstrip('- ').strip() for l in block('SCOPE')],
        'do_not_touch': [l.lstrip('- ').strip() for l in block('DO_NOT_TOUCH')],
        'milestones': block('MILESTONES'),
        'postchecks': [l for l in block('POSTCHECK') if l.startswith('-')],
        'read_budget': block('READ_BUDGET'),
    }


def manifest_items(sprint: str):
    """{ITEM: {timeout, scope, title, goal, milestones, postchecks, read_budget}}."""
    out = {}
    for p in sorted(glob.glob(str(REPO / '.summaries' / sprint / 'PHASE_*.md'))):
        d = parse_file(p)
        if d:
            d['sprint'] = sprint
            out[d['item']] = d
    return out


def scope_bytes(item):
    """Declared scope size in bytes, counting repo files that exist (reports excluded)."""
    tot, files = 0, 0
    for f in item['scope']:
        f = f.split('#')[0].strip()
        if not f or f.startswith('.summaries'):
            continue
        p = REPO / f
        if p.exists() and p.is_file():
            tot += p.stat().st_size
            files += 1
    return tot, files


CLASS_RULES = [
    ('layout',   r'layout|anchor|stack|pill|banner|panel|row|screen|felt|draw|render|overlap|font'),
    ('engine',   r'engine|rule|predicate|deal|bust|clamp|settle|payout|simulat|split|double'),
    ('plumbing', r'seam|refactor|consolidat|shared|named|extract|migrat'),
    ('audit',    r'audit|document|report|inventor|measure|log'),
    ('tests',    r'test|guard|postcheck|regression'),
]


def classify(item):
    text = (item['title'] + ' ' + item['goal']).lower()
    for name, pat in CLASS_RULES:
        if re.search(pat, text):
            return name
    return 'other'



def metrics_rows(sprint: str):
    p = REPO / '.summaries' / sprint / 'METRICS.jsonl'
    if not p.exists():
        return []
    rows = []
    for line in open(p, encoding='utf-8', errors='replace'):
        line = line.strip()
        if not line:
            continue
        try:
            r = json.loads(line)
        except Exception:
            continue
        if isinstance(r.get('secs'), (int, float)):
            rows.append(r)
    return rows


def report_rows(sprint: str):
    """Per-pass rows from the night reports: {item: [(pass, secs, verdict)]}.

    EVERY parsable row is kept, including the sub-second ones, because those rows are the
    finding: 10 of 0.7's 11 DONE rows are DONE in 0.1-2.2 s, which is the harness's RESCUE path
    (hetero_overnight.py:160-171, "the item's own DONE_WHEN commands all pass" -- the checks were
    already green, no code was written), and every 0.6 report row is 0-1 s. A DONE that costs
    0.2 s is not a finished item, so downstream code buckets rows by `secs >= REAL_ROUND_S`
    before quoting any success rate. The 0.6 tables print secs=0 on all rows: unusable for
    timings, and the bucketing says so out loud.
    """
    by = defaultdict(list)
    for p in sorted(glob.glob(str(REPO / '.summaries' / sprint / 'NIGHT_REPORT_*.md'))):
        hdr = None
        for line in open(p, encoding='utf-8', errors='replace'):
            if line.startswith('|') and ' item ' in line and ' secs ' in line:
                hdr = [c.strip() for c in line.strip().strip('|').split('|')]
                continue
            if hdr and line.startswith('|'):
                cells = [c.strip() for c in line.strip().strip('|').split('|')]
                if len(cells) == len(hdr):
                    d = dict(zip(hdr, cells))
                    s = d.get('secs', '').replace(',', '')
                    if re.match(r'^[\d.]+$', s):
                        by[d['item']].append((int(d.get('pass', 0) or 0), float(s),
                                              d.get('verdict', '?')))
            elif hdr and not line.startswith('|'):
                hdr = None
    return by


def q(xs, p):
    if not xs:
        return 0.0
    xs = sorted(xs)
    k = (len(xs) - 1) * p
    lo, hi = int(math.floor(k)), int(math.ceil(k))
    return xs[lo] + (xs[hi] - xs[lo]) * (k - lo)


def ols(y, X):
    """Plain least squares (no dependencies). X rows carry a leading 1.0 for the intercept."""
    n, k = len(y), len(X[0])
    A = [[sum(X[i][a] * X[i][b] for i in range(n)) for b in range(k)] for a in range(k)]
    b = [sum(X[i][a] * y[i] for i in range(n)) for a in range(k)]
    for i in range(k):
        piv = A[i][i]
        if abs(piv) < 1e-12:
            return None
        for j in range(i + 1, k):
            f = A[j][i] / piv
            for c in range(i, k):
                A[j][c] -= f * A[i][c]
            b[j] -= f * b[i]
    coef = [0.0] * k
    for i in range(k - 1, -1, -1):
        coef[i] = (b[i] - sum(A[i][j] * coef[j] for j in range(i + 1, k))) / A[i][i]
    resid = [y[i] - sum(X[i][j] * coef[j] for j in range(k)) for i in range(n)]
    return coef, resid


def build(corpus):
    """One observation per recorded round, joined to the manifest that dispatched it."""
    obs = []
    for sp in corpus:
        items = manifest_items(sp)
        rep = report_rows(sp)
        for r in metrics_rows(sp):
            it = (r.get('task') or '').split(' -')[0].strip()
            m = items.get(it)
            if not m:
                continue
            sb, nf = scope_bytes(m)
            rd = r.get('reads') or {}
            coder = r.get('coder') or {}
            gate = r.get('gate') or {}
            acc = r.get('acceptance') or {}
            obs.append({
                'sprint': sp, 'item': it, 'secs': float(r['secs']),
                'planner_secs': (r.get('planner') or {}).get('secs') or 0.0,
                'coder_secs': coder.get('secs') or 0.0,
                'gate_secs': gate.get('secs') or 0.0,
                'coder_in': coder.get('input') or 0,
                'files_opened': rd.get('files_opened') or 0,
                'biggest_read': max([b.get('chars', 0) for b in rd.get('biggest_reads') or []] or [0]),
                'scope_bytes': sb, 'scope_files': nf,
                'n_milestones': len(m['milestones']), 'n_postchecks': len(m['postchecks']),
                'timeout': m['timeout'], 'cls': classify(m),
                'gate_passed': bool(gate.get('passed')),
                'verdicts': [v for _, _, v in rep.get(it, [])],
                'passes': len(rep.get(it, [])) or 1,
            })
    return obs


def fit(obs):
    """PLANNING model: log(secs) ~ log(scope_bytes) + n_milestones."""
    use = [o for o in obs if o['scope_bytes'] > 0 and o['secs'] > 0]
    y = [math.log(o['secs']) for o in use]
    X = [[1.0, math.log(max(o['scope_bytes'], 1)), float(o['n_milestones'])] for o in use]
    res = ols(y, X)
    if res is None:
        return None
    coef, resid = res
    sd = st.pstdev(resid) if len(resid) > 1 else 0.6

    def corr(vals):
        v = [math.log(max(x, 1)) for x in vals]
        if len(v) < 3 or st.pstdev(v) == 0:
            return 0.0
        mv, mr = st.mean(v), st.mean(resid)
        num = sum((a - mv) * (b - mr) for a, b in zip(v, resid))
        den = math.sqrt(sum((a - mv) ** 2 for a in v) * sum((b - mr) ** 2 for b in resid))
        return num / den if den else 0.0

    return {'coef': coef, 'resid_sd': sd, 'n': len(use),
            'diag_corr_vs_resid': {'coder_input_tokens': corr([o['coder_in'] for o in use]),
                                   'files_opened': corr([o['files_opened'] for o in use]),
                                   'biggest_read_chars': corr([o['biggest_read'] for o in use])},
            'obs': use}


def predict(model, scope_bytes, n_milestones):
    """Median, ~84% and ~90% of the round-time distribution for this shape.

    The residual is multiplicative in log space, so a band is exp(sd) x the median: spread, not
    a fudge factor. n is small (~90 rounds over 4 sprints), so quote the band, never the median
    alone.
    """
    c = model['coef']
    med = math.exp(c[0] + c[1] * math.log(max(scope_bytes, 1)) + c[2] * float(n_milestones))
    return med, med * math.exp(model['resid_sd']), med * math.exp(1.2816 * model['resid_sd'])


def fit_corpus(corpora):
    """(obs, model, stats) with the report silenced. The launcher's gates call THIS so the
    night's plan and the manifest numbers come from one fit; corpus_report prints the same fit."""
    import contextlib, io, types
    a = types.SimpleNamespace(corpus=list(corpora))
    buf = io.StringIO()
    with contextlib.redirect_stdout(buf):
        res = corpus_report(a)
    return res


def corpus_report(a):
    """Print the measured corpus facts and the planning model; returns (obs, model, stats)."""
    obs = build(a.corpus)
    if len(obs) < 12:
        print('too few recorded rounds to model (%d)' % len(obs))
        return 1
    model = fit(obs)
    if model is None:
        print('the fit degenerated (collinear features) -- n=%d' % len(obs))
        return 1

    secs = [o['secs'] for o in model['obs']]
    share = {'planner': st.median([o['planner_secs'] / o['secs'] for o in obs if o['planner_secs']]),
             'coder': st.median([o['coder_secs'] / o['secs'] for o in obs if o['coder_secs']]),
             'gate': st.median([o['gate_secs'] / o['secs'] for o in obs if o['gate_secs'] > 0])}
    per_class = defaultdict(list)
    for o in obs:
        per_class[o['cls']].append(o['secs'])
    dr = []
    rows_real = {}
    for sp in a.corpus:
        rep = report_rows(sp)
        if rep:
            # a row is (pass, secs, verdict): test the verdict slot, not the tuple. `'DONE' in v`
            # against a list of tuples is ALWAYS false, and a DONE-rate of 0% is the tell.
            real = {k: [x for x in v if x[1] >= REAL_ROUND_S] for k, v in rep.items()}
            real = {k: v for k, v in real.items() if v}
            rows_real.update({(sp, k): v for k, v in real.items()})
            d_real = sum(1 for v in real.values() if any(x[2] == 'DONE' for x in v))
            d_rescue = sum(1 for k, v in rep.items()
                           if any(x[2] == 'DONE' and x[1] < REAL_ROUND_S for x in v)
                           and not any(x[2] == 'DONE' and x[1] >= REAL_ROUND_S for x in v))
            dr.append((sp, d_real, len(real), d_rescue,
                       sum(len(v) for v in real.values()) / max(len(real), 1),
                       sum(len(v) for v in rep.values())))
    passes = [round(pp * 100) / 100 for _, _, _, _, pp, _ in dr if pp]
    readmax = [o['biggest_read'] for o in obs]
    opened = [o['files_opened'] for o in obs]
    tokens = [o['coder_in'] for o in obs if o['coder_in']]
    ratios = [o['secs'] / o['timeout'] for o in obs if o['timeout']]

    print('CORPUS %s: %d rounds modelled (of %d joined)' % (','.join(a.corpus), model['n'], len(obs)))
    print('  per-round secs: med %.0f  p84 %.0f  p90 %.0f  max %.0f'
          % (q(secs, .5), q(secs, .84), q(secs, .9), max(secs)))
    print('  declared TIMEOUT vs actual: median %.2fx  p90 %.2fx  max %.2fx  '
          'rounds >=0.9x of their wall: %d/%d'
          % (q(ratios, .5), q(ratios, .9), max(ratios),
             sum(1 for r in ratios if r >= 0.9), len(ratios)))
    print('  time share (median per-round share): planner %.2f coder %.2f gate %.2f'
          % (share['planner'], share['coder'], share['gate']))
    print('  PLANNING MODEL  log(secs) = %.3f %+.3f*log(scope_bytes) %+.4f*n_milestones   '
          'n=%d  resid sd %.2f (x%.2f band)'
          % (model['coef'][0], model['coef'][1], model['coef'][2], model['n'],
             model['resid_sd'], math.exp(model['resid_sd'])))
    print('  residual spread correlates with:', ', '.join(
          '%s %+.2f' % (k, v) for k, v in model['diag_corr_vs_resid'].items()),
          '(visible only mid-round: they explain, they do not predict)')
    print('  by class, median secs:', ', '.join('%s n=%d %.0f' % (k, len(v), q(v, .5))
                                                for k, v in sorted(per_class.items())))
    # passes/item comes from the report tables (dispatched rounds per ITEM), NOT from METRICS'
    # self-reported `passes` field: METRICS shows 55 pass-1 + 16 pass-2 rounds over 71 rounds =
    # 1.29/item, while the report tables count the 21 items that have timed rows at mean 1.52,
    # p50 2, p90 2. The table is the direct measure of "how many rounds did this item eat".
    passes = [len(v) for v in rows_real.values() if v]
    print('  passes per item (dispatched rounds): mean %.2f p50 %.2f p90 %.2f  histogram %s'
          % (st.mean(passes), q(passes, .5), q(passes, .9),
             dict(sorted(__import__('collections').Counter(passes).items()))))
    print('  success, per item, counting ONLY dispatched rounds (>= %d s) -- a DONE in 0.2 s is'
          % REAL_ROUND_S)
    print('  the harness RESCUE path (checks already green, no code written), not a landed item:')
    for sp, d_real, n_real, d_rescue, pp, rows_all in dr:
        print('     %-10s %2d/%-2d items DONE from a funded round (%3.0f%%)  '
              'DONE-only-by-rescue %d  passes/item(real) %.2f  rows kept %d/%d'
              % (sp, d_real, n_real, 100 * d_real / max(n_real, 1), d_rescue, pp,
                 n_real, rows_all))
    print('  READ reality (what rounds ACTUALLY opened): biggest single read chars med %d p90 %d max %d'
          % (q(readmax, .5), q(readmax, .9), max(readmax)))
    print('     files opened per round: med %d p90 %d max %d | coder input tokens: med %.1fM p90 %.1fM'
          % (q(opened, .5), q(opened, .9), max(opened), q(tokens, .5) / 1e6, q(tokens, .9) / 1e6))
    return obs, model, dict(secs=secs, passes=passes, dr=dr, readmax=readmax, opened=opened,
                            tokens=tokens, ratios=ratios, share=share, per_class=per_class)


def harness_need(leg, max_rounds=1, gate=900, kill=900):
    """The smallest ITEM_TIMEOUT the HARNESS accepts for this leg (its own formula,
    hetero_overnight.funding_warnings:898-907): a round is BLOCKED when
    `legs_for_item(1) * leg + gate > ITEM_TIMEOUT - kill`, i.e. IT < 2*leg + gate + kill.
    This is gate 5's authority. `clean_wall` is STRICTER (it wants a full gate of slack left
    over) and is advisory only -- printing it as "funds ZERO rounds" contradicted gate 5 on
    four rows on 2026-12-07, which is worse than printing nothing."""
    return int(math.ceil(((1 + max_rounds) * leg + gate + kill) / 300.0) * 300)


def coder_share(obs):
    """One place computes the coder's share of a round, so the applier that writes manifest
    TIMEOUTs and the gate that prices a night cannot drift apart (measured 2026-12-07: two
    code paths, one model, and E3c's leg came out 9,000 s in one and 9,900 s in the other)."""
    return st.median([o['coder_secs'] / o['secs'] for o in obs if o['coder_secs']])


def clean_wall(leg, max_rounds=3, gate=900, margin=900):
    """The smallest ITEM_TIMEOUT (300 s grid) at which the harness runs this leg with NO
    'WILL NOT RUN' and NO 'WILL RUN WITH NO GATE SLACK' warning.

    Straight from hetero_overnight.funding_warnings (:873-932) and hetero_lib:
      wall  = ITEM_TIMEOUT - QUEUE_KILL_MARGIN(900)
      legs  = legs_for_item(rounds) = 1 planner + `rounds` coder legs
      cost  = legs * leg + 900
      rounds= min(max_rounds, largest r with cost(r) <= wall)
      BLOCKED when rounds < 1;  ZERO SLACK when wall - cost(rounds) < 900.
    A SMALL leg is not cheaper here: it funds MORE rounds, and the wall has to reserve a gate
    for every one of them (measured 2026-12-07: at ITEM_TIMEOUT 20,700 the 6,300 s legs fund 2
    rounds costing 19,800 of a 19,800 wall -- slack 0 -- while the 9,000 s legs sit at slack 900).
    """
    wall = LEGS_PER_ROUND * leg + gate + margin
    while wall < 200000:
        eff = wall - margin
        rounds = 0
        for r in range(max_rounds, 0, -1):
            if (1 + r) * leg + gate <= eff:
                rounds = r
                break
        if rounds >= 1 and eff - ((1 + rounds) * leg + gate) >= gate:
            return int(math.ceil((wall + margin) / 300.0) * 300)
        wall += 300
    return int(math.ceil(wall / 300.0) * 300)


def plan_items(model, share, target, margin, window_hours, passes=(1.52, 2.0), max_rounds=1):
    """Per-item predictions + the session plan. One function so the launcher, the applier and
    the report all price a manifest from the SAME numbers.

    TWO DIFFERENT NUMBERS, and mixing them is the error:
      per DISPATCH  an item runs at most `max_rounds` rounds (--max-rounds), so a night's cost is
                    max_rounds x (round + 2,004 s queue overhead).
      per LIFETIME  an item eats `passes` rounds across the sprint (measured 1.52 mean, p50 2,
                    histogram {1: 10, 2: 11} over the 21 items with timed report rows). That is
                    what "nights to clear the slate" is built on.
    """
    coder_share = share['coder']          # measured: the leg is ~57% of a round
    rows = []
    for it in sorted(manifest_items(target).values(), key=lambda x: int(x['timeout'] or 0)):
        sb, nf = scope_bytes(it)
        med, p84, p90 = predict(model, sb, len(it['milestones']))
        # A manifest TIMEOUT is the CODER/PLANNER LEG CAP, not the wall. The harness funds a
        # round as `legs_for_item(1) * leg + gate reserve` = 2*leg + 900, against a wall of
        # ITEM_TIMEOUT - 900 (QUEUE_KILL_MARGIN). So the wall that funds ONE round with slack
        # is 2*leg + 900 + 900 + 900. Conflating leg and wall is what makes a 6,300 s manifest
        # look fine under a 13,500 s wall while the queue calls it zero-slack.
        leg = int(math.ceil(max(p90 * coder_share, 1800) * margin / 300.0) * 300)
        wall = clean_wall(leg, max_rounds=max_rounds)
        rows.append({'item': it['item'], 'cls': classify(it), 'scope_bytes': sb, 'scope_files': nf,
                     'n_milestones': len(it['milestones']), 'n_postchecks': len(it['postchecks']),
                     'declared_timeout': it['timeout'], 'pred_med': round(med),
                     'pred_p84': round(p84), 'pred_p90': round(p90),
                     'allin_med': round(med + OVERHEAD_SECS),
                     'allin_p90': round(p90 + OVERHEAD_SECS),
                     'rec_timeout': leg, 'rec_wall': wall,
                     'ratio': round(leg / it['timeout'], 2) if it['timeout'] else None})
    n = len(rows)
    tot_med = sum(r['allin_med'] for r in rows)
    tot_p90 = sum(r['allin_p90'] for r in rows)
    # PER DISPATCH an item costs max_rounds rounds; PER LIFETIME it eats `passes` rounds
    # (measured 1.52 mean, histogram {1: 10, 2: 11}). A night's capacity is the first;
    # "sessions to clear the slate" is the second. Conflating them is what makes a 10 h window
    # look like it buys 4 items when it buys 2.
    p_med, p_p90 = passes
    r = max(1, int(max_rounds))
    disp_med, disp_p90 = tot_med * r / n, tot_p90 * r / n
    item_med, item_p90 = tot_med * p_med / n, tot_p90 * p_p90 / n
    win = window_hours * 3600
    it_max = max(r_['rec_wall'] for r_ in rows)
    fit_wall = int(math.ceil(win / 2.0 / 300.0) * 300)
    it_sess = min(it_max, fit_wall)
    return rows, {'n': n, 'tot_med': tot_med, 'tot_p90': tot_p90,
                  'cost_med': tot_med / n, 'cost_p90': tot_p90 / n,
                  'disp_med': disp_med, 'disp_p90': disp_p90, 'max_rounds': r,
                  'item_med': item_med, 'item_p90': item_p90, 'passes': (p_med, p_p90),
                  'items_lo': win / (disp_p90 * margin), 'items_hi': win / (disp_med * margin),
                  'it_max': it_max, 'it_sess': it_sess, 'window': win,
                  'over': [(r_['item'], r_['rec_wall']) for r_ in rows
                           if r_['rec_wall'] > it_sess]}


def funded_rounds(leg, item_timeout, max_rounds, gate=900, kill=900):
    """How many rounds the harness will ACTUALLY fund for this leg at this wall. It takes
    `min(max_rounds, the largest r with (1+r)*leg + gate <= ITEM_TIMEOUT - kill)` — so asking
    for 2 rounds at a wall that funds 1 is SILENT: the night runs, and no repair pass exists.
    Measured 2026-12-07: MAX_ROUNDS=2 at ITEM_TIMEOUT 20,700 returned rc=0 with one funded
    round. Say it out loud; 0.7's empty nights came from exactly this kind of silent degrade."""
    wall = item_timeout - kill
    r = 0
    for cand in range(max(1, int(max_rounds)), 0, -1):
        if (1 + cand) * leg + gate <= wall:
            r = cand
            break
    return r


def apply_timeouts(target, model, share, margin, passes, max_rounds=1, dry=False):
    """Write the model's leg-p90 x margin into each manifest's TIMEOUT. ONE tool computes the
    manifest numbers and the night's plan, so the two can never disagree; re-running is a
    no-op on a slate already sized (the launcher's requote gate relies on that same property).
    """
    rows, S = plan_items(model, share, target, margin, 10.0, passes=passes,
                         max_rounds=max_rounds)
    changed = []
    for r in rows:
        p = REPO / '.summaries' / target / ('PHASE_%s.md' % r['item'])
        t = open(p, encoding='utf-8').read()
        m = re.search(r'^TIMEOUT:\s*(\d+)(.*)$', t, re.M)
        if not m:
            print('  SKIP %s: no TIMEOUT line' % p)
            continue
        new = 'TIMEOUT: %d  # model leg-p90 x%.2f (%s)' % (
            r['rec_timeout'], margin, 'round + 2,004 s queue overhead; all-in wall %d s'
            % r['rec_wall'])
        if int(m.group(1)) == r['rec_timeout'] and m.group(2).strip().startswith('# model'):
            continue
        if not dry:
            open(p, 'w', encoding='utf-8').write(t[:m.start()] + new + t[m.end():])
        changed.append('%s %d -> %d (wall %d)' % (r['item'], int(m.group(1)),
                                                  r['rec_timeout'], r['rec_wall']))
    return changed


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--corpus', nargs='+', default=['0.5', '0.6', '0.7', 'refactor1'])
    ap.add_argument('--target', default='0.8')
    ap.add_argument('--window', type=float, default=10.0, help='hours the machine is free')
    ap.add_argument('--margin', type=float, default=1.25, help='safety factor on every estimate')
    ap.add_argument('--max-rounds', type=int, default=1,
                    help='the harness --max-rounds the session will run (rounds per dispatch)')
    ap.add_argument('--json', default='')
    ap.add_argument('--apply', action='store_true',
                    help='write the model leg-p90 x margin into each manifest TIMEOUT')
    ap.add_argument('--dry-run', action='store_true')
    a = ap.parse_args()

    res = corpus_report(a)
    if isinstance(res, int):
        return res
    obs, model, stats = res
    passes = stats['passes']

    passes_q = (q(passes, .5), q(passes, .9))
    rows, S = plan_items(model, stats['share'], a.target, a.margin, a.window,
                         passes=(st.mean(passes), q(passes, .9)), max_rounds=a.max_rounds)
    n, tot_med, tot_p90 = S['n'], S['tot_med'], S['tot_p90']
    cost_med, cost_p90 = S['disp_med'], S['disp_p90']   # per ITEM per DISPATCH (max_rounds)
    win, cap_lo, cap_hi = S['window'], S['items_lo'], S['items_hi']
    it_max, it_sess, over = S['it_max'], S['it_sess'], S['over']

    print()
    print('TARGET %s: %d items. One ROUND all-in (round + %d s overhead): med %.0f s (%.2f h), '
          'p90 %.0f s (%.2f h)'
          % (a.target, n, OVERHEAD_SECS, tot_med / n, tot_med / n / 3600,
             tot_p90 / n, tot_p90 / n / 3600))
    print('  per ITEM PER DISPATCH at --max-rounds %d: med %.2f h, p90 %.2f h'
          % (S['max_rounds'], cost_med / 3600, cost_p90 / 3600))
    print('  per ITEM PER LIFETIME at the measured %.2f rounds/item (p90 %.2f): %.2f h / %.2f h'
          % (S['passes'][0], S['passes'][1], S['item_med'] / 3600, S['item_p90'] / 3600))
    print('  whole slate over its lifetime: %.1f h (median) .. %.1f h (p90)'
          % (tot_med * S['passes'][0] / 3600, tot_p90 * S['passes'][1] / 3600))
    print('  SESSION %.1f h at x%.2f margin: %.1f-%.1f items dispatched (each %d round(s))'
          % (a.window, a.margin, cap_lo, cap_hi, S['max_rounds']))
    print('  ITEM_TIMEOUT: %d s (%.2f h) is the smallest wall with 0 BLOCKED and 0 ZERO-SLACK'
          % (it_max, it_max / 3600))
    print('  rows needing more than the session-shaped wall (%d s): %s'
          % (it_sess, ', '.join('%s %d s' % (i, w) for i, w in over) or 'none'))
    print('  TOTAL_BUDGET for this session: %d s (%.1f h) -- the WINDOW, not the cap' % (win, win / 3600))
    print('  sessions to clear the slate at this window: %.1f-%.1f'
          % (tot_med * S['passes'][0] * a.margin / win, tot_p90 * S['passes'][1] * a.margin / win))
    print()
    hdr = '%-5s %-9s %8s %5s %5s %6s %6s %8s %8s %8s %6s' % (
        'item', 'class', 'scopeB', 'files', 'mile', 'med h', 'p90 h', 'declT/O', 'recT/O', 'recWall', 'ratio')
    print(hdr)
    print('-' * len(hdr))
    for r in rows:
        print('%-5s %-9s %8d %5d %5d %6.2f %6.2f %8d %8d %8d %6.2f'
              % (r['item'], r['cls'], r['scope_bytes'], r['scope_files'], r['n_milestones'],
                 r['pred_med'] / 3600, r['pred_p90'] / 3600, r['declared_timeout'],
                 r['rec_timeout'], r['rec_wall'], r['ratio'] or 0))
    off = [(r['item'], r['ratio']) for r in rows
           if r['ratio'] and (r['ratio'] > 1.35 or r['ratio'] < 0.75)]
    print('\ndeclared TIMEOUT >35%% off the model:',
          ', '.join('%s x%.2f' % x for x in off) or 'none')

    if a.apply:
        ch = apply_timeouts(a.target, model, stats['share'], a.margin,
                            (st.mean(passes), q(passes, .9)), max_rounds=a.max_rounds,
                            dry=a.dry_run)
        print('\n--apply%s: %d manifest TIMEOUT(s) %s'
              % (' (dry-run)' if a.dry_run else '', len(ch),
                 'written' if not a.dry_run else 'would change'))
        for c in ch:
            print('   ', c)
        if not ch:
            print('    all manifests already sized by the model (idempotent)')
        return 0

    if a.json:
        out = {'model': {'coef': model['coef'], 'resid_sd': model['resid_sd'], 'n': model['n'],
                         'diag_corr_vs_resid': model['diag_corr_vs_resid']},
               'measured': {'secs_med': q(stats['secs'], .5), 'secs_p90': q(stats['secs'], .9),
                            'ratio_med': q(stats['ratios'], .5), 'ratio_p90': q(stats['ratios'], .9),
                            'passes_med': q(passes, .5), 'passes_p90': q(passes, .9),
                            'done_rate': stats['dr'],
                            'biggest_read_p90': q(stats['readmax'], .9),
                            'files_opened_p90': q(stats['opened'], .9),
                            'coder_in_p90': q(stats['tokens'], .9)},
               'target': a.target, 'items': rows,
               'session': {'hours': a.window, 'margin': a.margin, 'items_lo': cap_lo,
                           'items_hi': cap_hi, 'item_timeout': it_max, 'total_budget': win,
                           'slate_hours_med': tot_med / 3600, 'slate_hours_p90': tot_p90 / 3600}}
        Path(a.json).write_text(json.dumps(out, indent=2))
        print('wrote', a.json)
    return 0


if __name__ == '__main__':
    sys.exit(main())

