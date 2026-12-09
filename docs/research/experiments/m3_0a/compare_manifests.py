import json, sys
IGN = {'build_id', 'elapsed_s', 'elapsed_seconds', 'duration_s', 'wall_clock_s', 'timestamp', 'manifest_path', 'output_dir'}
def walk(a, b, p, out):
    if isinstance(a, dict) and isinstance(b, dict):
        for k in sorted(set(a) | set(b)):
            if k in IGN: continue
            if k not in a or k not in b: out.append(f"{p}/{k}: only in {'new' if k in b else 'old'}"); continue
            walk(a[k], b[k], p + '/' + k, out)
    elif isinstance(a, list) and isinstance(b, list):
        if len(a) != len(b): out.append(f"{p}: len {len(a)} -> {len(b)}"); return
        for i, (x, y) in enumerate(zip(a, b)): walk(x, y, f"{p}[{i}]", out)
    elif a != b:
        out.append(f"{p}: {a} -> {b}")
old = json.load(open(sys.argv[1], encoding='utf-8')); new = json.load(open(sys.argv[2], encoding='utf-8'))
out = []; walk(old, new, '', out)
print(f"{len(out)} differences"); print('\n'.join(out))
