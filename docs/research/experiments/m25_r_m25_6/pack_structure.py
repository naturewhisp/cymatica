"""R-M25-6: structure of a sealed evaluation pack under the two permutation designs (no answers used).

  python -I pack_structure.py --truth artifacts/sealed/evaluation_pack_v3/evaluation_truth.json --out <json>

Super-group (dossier §4): t3-melody-v1 form of the phrase x section group (A and A' together, B apart). Design I
(dossier §4.1): truth labels permuted inside each (super-group, role) cell. Design II (Gemini, 2026-12-02): each
(super-group, role, truth) collapsed to one unit, truth bits permuted among units inside each role.
"""
import argparse
import json
from collections import defaultdict
from math import comb
from pathlib import Path

FORMS = ['S', 'SP', 'V', 'SP', 'S', 'F', 'V', 'C']


def super_group(phrase):
    form = 'Z' if phrase == 23 else FORMS[phrase % 8]
    return f"{'B' if 8 <= phrase < 16 else 'AA'}:{form}"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--truth', required=True)
    ap.add_argument('--out', required=True)
    a = ap.parse_args()
    t = json.loads(Path(a.truth).read_text())
    obs = []  # (super-group, role, truth, negative kind, kind)
    for w in t['blind']:
        if w['kind'] == 'catch':
            continue
        for role, r in w['roles'].items():
            pos = r['signal'] == 'PRESENT'
            obs.append((super_group(w['phrase']), role, pos, r.get('negative_kind', ''), w['kind']))
    cells = defaultdict(lambda: [0, 0])
    for sg, role, pos, _, _ in obs:
        cells[(sg, role)][0 if pos else 1] += 1
    informative = {k: v for k, v in cells.items() if v[0] and v[1]}
    distinct_i = 1
    for p, n in informative.values():
        distinct_i *= comb(p + n, p)
    units = defaultdict(set)
    neg_kind = defaultdict(set)
    for sg, role, pos, nk, _ in obs:
        units[role].add((sg, pos))
        if not pos:
            neg_kind[(role, sg)].add(nk)
    per_role, distinct_ii = {}, 1
    for role, us in sorted(units.items()):
        p = sum(1 for _, pos in us if pos)
        n = len(us) - p
        natural = sum(1 for (sg, pos) in us if not pos and 'natural' in neg_kind[(role, sg)])
        removal_only = sum(1 for (sg, pos) in us if not pos and neg_kind[(role, sg)] == {'removal'})
        per_role[role] = {'units': len(us), 'positive_units': p, 'negative_units': n, 'negative_units_with_natural': natural,
                          'negative_units_removal_only': removal_only, 'distinct_assignments': comb(len(us), p)}
        distinct_ii *= comb(len(us), p)
    dup = [w for w in t['blind'] if w['kind'] == 'duplicate']
    out = {
        'pack': t['pack_version'], 'blind_windows': len(t['blind']), 'observations': len(obs),
        'super_groups': sorted({o[0] for o in obs}),
        'design_I_within_cell': {'cells': len(cells), 'informative_cells': len(informative),
                                 'informative_cells_by_role': {r: sum(1 for (sg, rr) in informative if rr == r) for r in sorted(units)},
                                 'informative_cells_negatives_removal_only': sum(1 for (sg, r) in informative
                                                                                if neg_kind[(r, sg)] == {'removal'}),
                                 'distinct_permutations': distinct_i, 'p_min': 1 / distinct_i},
        'design_II_collapsed_units': {'per_role': per_role, 'distinct_permutations': distinct_ii, 'p_min': 1 / distinct_ii},
        'duplicates': [{'id': w['id'], 'of': w['duplicate_of'], 'phrase': w['phrase']} for w in dup],
    }
    Path(a.out).write_text(json.dumps(out, indent=1) + '\n', encoding='utf-8', newline='\n')
    print(json.dumps(out, indent=1))


if __name__ == '__main__':
    main()
