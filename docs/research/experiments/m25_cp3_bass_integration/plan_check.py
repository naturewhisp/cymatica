"""B1-B2 of D-M2-57 (declaration in docs/progress.md): the bass line of the plan against the prototype line, the other
events against the D-M2-58 plan.

  python -I plan_check.py --before <plan of D-M2-58> --after <plan with the bass> --proto <bass_line.csv of I10 bis> --out <json>
"""
import argparse
import csv
import json
import math
from pathlib import Path


def main():
    ap = argparse.ArgumentParser()
    for o in ('before', 'after', 'proto', 'out'):
        ap.add_argument('--' + o, required=True)
    a = ap.parse_args()
    old = [r for r in csv.DictReader(open(a.before)) if not r['event_id'].startswith('#')]
    new = [r for r in csv.DictReader(open(a.after)) if not r['event_id'].startswith('#')]
    proto = [line.strip().split(',') for line in open(a.proto) if line.strip()]
    bass = [r for r in new if r['lane'] == '1']
    rest = [r for r in new if r['lane'] != '1']
    keys = ['event_id', 'section', 'phrase', 'role', 'sample_frame', 'duration_frames', 'pitch_hz', 'velocity', 'timbre']
    midi = lambda hz: round(69 + 12 * math.log2(float(hz) / 440))  # noqa: E731
    pb = sorted((int(p[2]), int(p[3]), midi(p[4])) for p in proto)
    nb = sorted((int(b['sample_frame']), int(b['duration_frames']), midi(b['pitch_hz'])) for b in bass)
    out = {
        'B2_other_events_identical': len(rest) == len(old) and all(all(x[k] == y[k] for k in keys) for x, y in zip(old, rest)),
        'other_events': len(rest),
        'B1_bass_notes': len(nb), 'prototype_notes': len(pb),
        'B1_max_onset_diff_frames': max(abs(x[0] - y[0]) for x, y in zip(pb, nb)),
        'B1_onsets_differing': sum(x[0] != y[0] for x, y in zip(pb, nb)),
        'B1_max_duration_diff_frames': max(abs(x[1] - y[1]) for x, y in zip(pb, nb)),
        'B1_pitch_mismatches': sum(x[2] != y[2] for x, y in zip(pb, nb)),
        'bass_roles': sorted({b['role'] for b in bass}), 'bass_timbres': sorted({b['timbre'] for b in bass}),
        'bass_velocity_by_section': sorted({(b['section'], b['velocity']) for b in bass}),
        'bass_midi_range': [min(x[2] for x in nb), max(x[2] for x in nb)],
    }
    Path(a.out).write_text(json.dumps(out, indent=1) + '\n', encoding='utf-8', newline='\n')
    print(json.dumps(out, indent=1))


if __name__ == '__main__':
    main()
