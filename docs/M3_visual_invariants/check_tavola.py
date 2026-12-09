"""Numeric check of the D-M3-01 visual board (tavola.html).

Usage (from the repository root, project Python):
    tools/pyenv/.venv/Scripts/python.exe -I -B docs/M3_visual_invariants/check_tavola.py [--images]

Renders the board with headless Edge in a temporary directory and writes tavola_check.json next to
this file; --images also refreshes img/. It checks the board, not the game: the same bands become a
test of the runtime in M3.2d. Legibility for real observers is a separate check (DESIGN 13.3, M7).
"""
import argparse
import json
import re
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

import numpy as np
from PIL import Image

HERE = Path(__file__).resolve().parent
BOARD = HERE / 'tavola.html'
EDGE = Path(r'C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe')
RGB2Y = np.array([0.2126, 0.7152, 0.0722])
# Machado, Oliveira and Fernandes (2009), severity 1.0, applied to linear RGB.
CVD = {
    'protan': [[.152286, 1.052583, -.204868], [.114503, .786281, .099216], [-.003882, -.048116, 1.051998]],
    'deutan': [[.367322, .860646, -.227968], [.280085, .672501, .047413], [-.011820, .042940, .968881]],
    'tritan': [[1.255528, -.076749, -.178779], [-.078411, .930809, .147602], [.004733, .691367, .303900]],
}


def linear(srgb):
    c = np.asarray(srgb, float) / 255
    return np.where(c <= .04045, c / 12.92, ((c + .055) / 1.055) ** 2.4)


def lightness(lin):
    y = np.clip(np.asarray(lin) @ RGB2Y, 0, 1)
    return np.where(y > 216 / 24389, 116 * np.cbrt(y) - 16, y * 24389 / 27)


def hex_lin(h):
    return linear([int(h[i:i + 2], 16) for i in (1, 3, 5)])


def check_tokens(tk):
    """Returns (problems, measures) for the colour table alone."""
    bad, names = [], list(tk['bands'])
    L = {k: float(lightness(hex_lin(tk['colors'][k]))) for k in names}
    for k in names:
        lo, hi = tk['bands'][k]
        if not lo - .05 <= L[k] <= hi + .05:
            bad.append(f'{k}: L* {L[k]:.1f} outside [{lo}, {hi}]')
    for a, b in zip(names, names[1:]):
        if tk['bands'][a][1] > tk['bands'][b][0]:
            bad.append(f'bands {a} and {b} overlap')
    gaps = {}
    for kind, m in CVD.items():
        seq = [float(lightness(np.clip(np.array(m) @ hex_lin(tk['colors'][k]), 0, 1))) for k in names]
        step = np.diff(seq)
        gaps[kind] = {'lightness': dict(zip(names, np.round(seq, 1).tolist())), 'min_step': round(float(step.min()), 1)}
        if step.min() <= 0:
            bad.append(f'{kind}: lightness order not preserved')
    return bad, {'lightness': {k: round(v, 1) for k, v in L.items()}, 'cvd': gaps}


def shot(tmp, name, query, w=720, h=720):
    out = Path(tmp) / f'{name}.png'
    subprocess.run([str(EDGE), '--headless=new', '--disable-gpu', '--hide-scrollbars', '--no-first-run',
                    f'--user-data-dir={tmp}\\profile', '--force-device-scale-factor=1', '--virtual-time-budget=1500',
                    f'--window-size={w},{h}', f'--screenshot={out}', BOARD.as_uri() + query],
                   check=True, capture_output=True, timeout=90)
    # On Windows the launcher may return before its child process has written the file.
    for _ in range(300):
        try:
            with Image.open(out) as im:
                im.load()
            return out
        except (FileNotFoundError, OSError):
            time.sleep(.1)
    raise RuntimeError(f'no screenshot: {name}')


def check_white(png, tk):
    """Pixels brighter than the danger band must all belong to the Seme core."""
    cap, hi = tk['capture'], tk['bands']['danger'][1]
    L = lightness(linear(np.asarray(Image.open(png).convert('RGB'))))
    ys, xs = np.nonzero(L > hi + 1)
    cx, cy = (cap['size'] / 2 + cap['scale'] * v for v in cap['semeAt'])
    r = tk['geometry']['semeCoreRadius'] * cap['scale']
    far = np.hypot(xs + .5 - cx, ys + .5 - cy) > r + 1
    inside = int((~far).sum())
    bad = []
    if far.any():
        bad.append(f'{int(far.sum())} near-white pixels outside the Seme')
    if not inside:
        bad.append('no near-white pixel in the Seme core')
    return bad, {'near_white_in_seme': inside, 'near_white_elsewhere': int(far.sum()),
                 'seme_core_diameter_px': round(2 * r, 1), 'max_lightness': round(float(L.max()), 1)}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--images', action='store_true')
    args = ap.parse_args()
    tk = json.loads(re.search(r'id="tokens">\s*(\{.*?\})\s*</script>', BOARD.read_text(encoding='utf-8'), re.S).group(1))
    for m in CVD.values():
        assert np.allclose(np.sum(m, axis=1), 1, atol=2e-3)
    t = f"?view=scene&t={tk['capture']['sceneTime']}"
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as tmp:
        bad, tokens = check_tokens(tk)
        bad_white, white = check_white(shot(tmp, 'scene', t), tk)
        # Negative controls: the same checks must fail on deliberate defects.
        broken = json.loads(json.dumps(tk))
        broken['colors']['danger'] = '#ffffff'
        dim = json.loads(json.dumps(tk))
        dim['colors']['telegraph'] = dim['colors']['structure']
        neg = {'white_danger_token': check_tokens(broken)[0], 'telegraph_as_dark_as_structure': check_tokens(dim)[0],
               'white_danger_scene': check_white(shot(tmp, 'broken', t + '&break=white'), tk)[0]}
        problems = bad + bad_white + [f'negative control {k} did not fail' for k, v in neg.items() if not v]
        if args.images:
            img = HERE / 'img'
            img.mkdir(exist_ok=True)
            for name, q, w, h in (('scena_colori', t, 720, 720), ('scena_bianco_e_nero', t + '&mode=gray', 720, 720),
                                  ('tavola', '?t=2.2', 1180, 3560)):
                shutil.copy(shot(tmp, name, q, w, h), img / f'{name}.png')
    res = {'schema': 'm3_visual_board_check_v1', 'board': tk['version'], 'metric': tk['metric'],
           'tokens': tokens, 'scene': white, 'negative_controls': neg, 'problems': problems,
           'result': 'PASS' if not problems else 'FAIL'}
    (HERE / 'tavola_check.json').write_text(json.dumps(res, indent=1, ensure_ascii=False) + '\n', encoding='utf-8', newline='\n')
    print(json.dumps(res, indent=1, ensure_ascii=False))
    return 0 if not problems else 1


if __name__ == '__main__':
    sys.exit(main())
