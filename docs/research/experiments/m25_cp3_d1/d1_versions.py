"""CP-3 D1 bis: kick on the band accents and bass push (docs/research/M2_5_CP3_D1_Kick_Accents_Preregistration_bis.md).

  python -I d1_versions.py write   --plan <fixture_intents_seed1337.csv of ee42c23> --dir artifacts/cacp/tempo_ramp_v1 (empty)
  cymatica_game --cacp-run warped_plan_render_v1
  python -I d1_versions.py measure --plan ... --dir ... --out <json>

Three renders per version: the full plan (k3_G?), the kick alone (k3_G?kick) and the bass alone (k3_G?bass). With the
limiter at 0 the heard non-kick part is full - kick (the Corpo ducking by Pulso included); the bass sub-bus has no
ducking, so the bass-alone render is its contribution.
"""
import argparse
import csv
import json
import sys
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
for q in ('m25_cp3_accents', 'm25_cp3_bass', 'm25_cp3_kick', 'm25_cp3_melody', 'm25_cp3_transitions', 'expert_production_analysis'):
    sys.path.insert(0, str(HERE.parent / q))
import accent_investigation as AI  # noqa: E402
import bass_investigation as B  # noqa: E402
import bass_prototype as BP  # noqa: E402
import kick_presence as K  # noqa: E402
import stem_analysis as S  # noqa: E402
import tempo_ramp as T  # noqa: E402
import two_bar_prototype as P  # noqa: E402

FS = 48000
NAMES = ('G0', 'G1', 'G2')
KEEP_PHRASES = {12, 13, 22}          # declared displacement (D-M2-40) and kick rest (D-M2-44): kick as G0
CLIP = (40.0, 78.0)                  # 0:40-1:18
BASS_ID = 9 * 10 ** 6
KICK_ID = 8 * 10 ** 6


def read(plan):
    """Plan rows with the voice lane (D-M2-57), the open-pad NoteOffs in 'off'."""
    rows = list(csv.reader(open(plan)))
    head, body = rows[0], rows[1:]
    off = {r[1]: int(r[3]) for r in body if r[0] == '#noteoff'}
    li = head.index('lane')
    ev = []
    for r in body:
        if r[0] == '#noteoff':
            continue
        ev.append({'id': int(r[0]), 'role': int(r[3]), 'f': int(r[4]), 'd': int(r[5]), 'p': r[6], 'v': r[7], 't': r[8],
                   'off': off.get(r[0], 0), 'lane': int(r[li])})
    return ev


def rows(path, ev):
    with open(path, 'w', newline='\n') as w:
        for e in sorted(ev, key=lambda e: (e['f'], e['id'])):
            w.write(f"{e['id']},{e['role']},{e['f']},{e['d']},{e['p']},{e['v']},{e['t']},{e['off'] or ''},{e['lane']}\n")


def slot(f):
    return P.slot(f)


def band_accents(ev):
    """bar -> {step: priority} of the band accents (prio 1 the one, 2 dyad attack, 3 syncopated T3, 4 long T3)."""
    acc = {}
    for b in range(96):
        acc[b] = {0: 1}
    for e in ev:
        sl = slot(e['f'])
        b, s = sl // 16, sl % 16
        if s % 2:
            continue
        if e['role'] == 1 and e['lane'] == 0:
            acc[b][s] = min(acc[b].get(s, 9), 2)
        elif e['role'] == 3:
            dur = slot(e['f'] + e['d']) - sl
            if s % 4 == 2:
                acc[b][s] = min(acc[b].get(s, 9), 3)
            elif dur >= 6:
                acc[b][s] = min(acc[b].get(s, 9), 4)
    return acc


def kick_bars(ev):
    d = {}
    for e in ev:
        if e['role'] == 0:
            d.setdefault(slot(e['f']) // 16, {})[slot(e['f']) % 16] = e
    return d


def g1_kicks(ev):
    acc, kb, out, nid = band_accents(ev), kick_bars(ev), [], KICK_ID
    for b, q in sorted(kb.items()):
        if b // 4 in KEEP_PHRASES:
            out += list(q.values())
            continue
        tmpl = q.get(0, q[min(q)])
        steps = [s for s, _ in sorted(acc[b].items(), key=lambda x: (x[1], x[0]))][:4]
        if steps == [0]:
            steps.append(8)
        for s in sorted(steps):
            e = dict(tmpl)
            nid += 1
            e.update(id=nid, f=P.frame(b * 16 + s))
            out.append(e)
    return out


def bass_events(ev, kicks, push):
    """bass-v2-v1 on the given kicks (BP.line), on the plan grid; push adds the G2 sixteenth before off-beat kicks."""
    vel = {}
    for e in ev:
        if e['lane'] == 1:
            vel[slot(e['f']) // 512] = e['v']
    tmpl = next(e for e in ev if e['lane'] == 1)
    line, _ = BP.line(np.array(sorted(e['f'] for e in kicks)) / FS)
    out, nid = [], BASS_ID
    for n in line:
        s, t0 = BP.bar_time(n['bar'])
        st = n['bar'] * 16 + int(round((n['t'] - t0) / (BP.BAR[s] / 16)))
        nid += 1
        out.append(dict(tmpl, id=nid, f=P.frame(st), d=int(round(n['dur'] * FS)), p=P.hz(n['midi']), v=vel[s], off=0, lane=1, phrase=n['phrase'], bar=n['bar']))
    if not push:
        return out
    starts = {slot(e['f']): e for e in out}
    kslots = sorted(slot(e['f']) for e in kicks)
    for ks in kslots:
        b, k = ks // 16, ks % 16
        if k == 0 or b // 4 in BP.PEDAL | BP.SILENT:
            continue
        if (ks - 1) in starts or ks in starts:
            continue
        f = P.frame(ks - 1)
        for e in out:  # a previous note still sounding at k-1 is shortened to k-1
            if e['f'] < f < e['f'] + e['d']:
                e['d'] = f - e['f']
        s = b // 32
        root = BP.fold(BP.ROOTS[s][b % 4])
        nid += 1
        pe = dict(tmpl, id=nid, f=f, d=int(round(0.8 * BP.BAR[s] / 16 * FS)), p=P.hz(root), v=f"{float(vel[s]) * 0.6:.4f}", off=0, lane=1,
                  phrase=b // 4, bar=b)
        out.append(pe)
        starts[ks - 1] = pe
    return out


def version(ev, v):
    other = [e for e in ev if e['role'] != 0 and e['lane'] != 1]
    if v == 'G0':
        return other, [e for e in ev if e['role'] == 0], [e for e in ev if e['lane'] == 1]
    kicks = g1_kicks(ev)
    return other, kicks, bass_events(ev, kicks, v == 'G2')


def strip(x):
    return [{k: e[k] for k in ('id', 'role', 'f', 'd', 'p', 'v', 't', 'off', 'lane')} for e in x]


def write(a):
    ev, d = read(a.plan), Path(a.dir)
    d.mkdir(parents=True, exist_ok=True)
    for v in NAMES:
        other, kicks, bass = version(ev, v)
        rows(d / f'k3_{v}.csv', strip(other + kicks + bass))
        rows(d / f'k3_{v}kick.csv', strip(kicks))
        rows(d / f'k3_{v}bass.csv', strip(bass))
        print(v, 'kicks', len(kicks), 'bass', len(bass))


def per_bar(x):
    out = {}
    for e in x:
        out.setdefault(slot(e['f']) // 16, set()).add(slot(e['f']) % 16)
    return out


def symbolic(ev, v):
    other, kicks, bass = version(ev, v)
    kb, bb, acc = per_bar(kicks), per_bar(bass), band_accents(ev)
    # D-a: band accents with a kick, minus the share of eighths with a kick, over the bars with kicks
    hit = tot = 0
    ch = []
    for b, k in kb.items():
        a = set(acc[b])
        hit += len(a & k)
        tot += len(a)
        ch.append(len({s for s in k if s % 2 == 0}) / 8)
    bars = [(kb[b], set(), bb[b]) for b in sorted(kb) if b in bb and b // 4 not in BP.PEDAL | BP.SILENT]
    m = AI.metrics(bars)
    return {'Da_accents_with_kick': hit / tot, 'Da_chance': float(np.mean(ch)), 'Da_excess': hit / tot - float(np.mean(ch)),
            'Db_A1_excess': m['A1_excess'], 'A1_kicks_with_bass': m['A1_kicks_with_bass'], 'bass_on_kick': m['bass_on_kick'],
            'Dc_lhl_kick': m['lhl_per_onset_kick'], 'Dc_lhl_bass': m['lhl_per_onset_bass'], 'kicks': len(kicks), 'bass_notes': len(bass),
            'bars_measured': len(bars)}


def measure(a):
    ev, d = read(a.plan), Path(a.dir)
    man = json.loads((d / 'warped_plan_render_v1_manifest.json').read_text())
    full = {v: T.wav(d / f'k3_{v}.wav') for v in NAMES}
    n = min(len(x) for x in full.values())
    edges = [int(x * FS) for x in (*BP.START, BP.START[2] + 64.0)]
    out, V, clips = {'manifest': man}, {}, {}
    key = {}
    for v in NAMES:
        other, kicks, bass = version(ev, v)
        key[v] = sorted((e['role'], e['f'], e['d'], e['p'], e['v'], e['t'], e['off']) for e in other)
        mix = full[v][:n]
        kick = np.pad(T.wav(d / f'k3_{v}kick.wav'), ((0, n), (0, 0)))[:n]
        bassw = np.pad(T.wav(d / f'k3_{v}bass.wav'), ((0, n), (0, 0)))[:n]
        oth = mix - kick
        r = symbolic(ev, v)
        kf = np.array(sorted(e['f'] for e in kicks))
        bf = np.array(sorted(e['f'] for e in bass))
        bp, bo = K.band(kick, 40, 160), K.band(oth, 40, 160)
        cp, co = K.band(kick, 2000, 5000), K.band(oth, 2000, 5000)
        kb, bb = B.bp(kick, 40, 160), B.bp(bassw, 40, 160)
        for s in range(3):
            o = kf[(kf >= edges[s]) & (kf < edges[s + 1]) & (kf < n - 9600)]
            co_k = [k for k in o if len(bf) and np.abs(bf - k).min() <= int(.06 * FS) and (bb[k:k + 2880] ** 2).sum() > 1e-9]
            rr = [B.db((kb[k:k + 2880] ** 2).sum()) - B.db((bb[k:k + 2880] ** 2).sum()) for k in co_k]
            r['ABC'[s]] = {'P_body_db': float(np.median(K.db(K.win_energy(bp, o, .02, .12)) - K.db(K.win_energy(bo, o, .02, .12)))),
                           'P_click_db': float(np.median(K.db(K.win_energy(cp, o, 0, .015)) - K.db(K.win_energy(co, o, 0, .015)))),
                           'Q100': float(K.q100(kick, o)), 'R_coincident_db': float(np.median(rr)) if rr else None,
                           'coincident': len(co_k), 'kicks': int(len(o))}
        r['peak_dbfs'] = float(20 * np.log10(np.abs(mix).max()))
        r['lufs'] = S.integrated_lufs(mix, FS)
        r['kick_bars_kept_equal'] = sorted((slot(e['f']), e['v']) for e in kicks if slot(e['f']) // 64 in KEEP_PHRASES) == \
            sorted((slot(e['f']), e['v']) for e in ev if e['role'] == 0 and slot(e['f']) // 64 in KEEP_PHRASES)
        V[v] = r
        clips[v] = mix[int(CLIP[0] * FS):int(CLIP[1] * FS)].copy()
    lu = {v: S.integrated_lufs(clips[v], FS) for v in NAMES}
    renders = man['renders']
    out['versions'] = V
    out['clip_lufs_before_alignment'] = lu
    out['outcome'] = {
        'Da': all(V[v]['Da_excess'] >= 0.20 for v in ('G1', 'G2')),
        'Db': all(0.10 <= V[v]['Db_A1_excess'] <= 0.30 for v in ('G1', 'G2')),
        'Dc': all(V[v]['Dc_lhl_kick'] <= 0.60 for v in ('G1', 'G2')) and V['G1']['Dc_lhl_bass'] <= 0.70 and V['G2']['Dc_lhl_bass'] <= 0.80,
        'Dd': all(V[v][s]['P_body_db'] >= 6 and V[v][s]['R_coincident_db'] is not None and V[v][s]['R_coincident_db'] >= 6 and V[v][s]['Q100'] >= 0.75
                  for v in ('G1', 'G2') for s in 'ABC'),
        'De': key['G0'] == key['G1'] == key['G2'] and all(V[v]['kick_bars_kept_equal'] for v in NAMES),
        'Df': man['status'] == 'MEASURED' and len(renders) == 9 and all(x['max_gain_reduction_db'] == 0 and x['staged_at_end'] == 0 and
                                                                     x['backpressure_drops'] == 0 for x in renders) and
        all(V[v]['peak_dbfs'] <= -1 for v in NAMES)}
    Path(a.out).write_text(json.dumps(out, indent=1, default=lambda x: x.item()) + '\n', encoding='utf-8', newline='\n')
    print(json.dumps(out['outcome']))
    for v in NAMES:
        print(v, {k: (round(x, 3) if isinstance(x, float) else x) for k, x in V[v].items()})


if __name__ == '__main__':
    ap = argparse.ArgumentParser()
    ap.add_argument('mode', choices=('write', 'measure'))
    for o in ('plan', 'dir', 'out'):
        ap.add_argument('--' + o)
    a = ap.parse_args()
    (write if a.mode == 'write' else measure)(a)
