"""M2.5.6 P3: PCM check of the five windows annotated by session 2 of E5 (rule in progress.md, fixed before running).

Usage: python -I -B p3_pcm_check.py <public_blind_dir> <evaluation_truth.json> <out.json>
"""
import json
import sys
import wave

import numpy as np

TARGETS = ["w5379da20", "we7db4c11", "w62dd54a2", "we833bc72", "wbd7fcd07"]
FS = 48000


def read(path):
    with wave.open(path, "rb") as w:
        assert w.getsampwidth() == 2 and w.getframerate() == FS
        x = np.frombuffer(w.readframes(w.getnframes()), dtype="<i2").reshape(-1, w.getnchannels()).astype(np.int32)
    return x


def measures(x):
    clipped = int(np.count_nonzero(np.abs(x) >= 32767))
    mono = x.mean(axis=1) / 32768.0
    f = FS // 100  # 10 ms
    n = len(mono) // f
    rms = np.sqrt(np.mean(mono[: n * f].reshape(n, f) ** 2, axis=1) + 1e-20)
    db = 20 * np.log10(rms)
    edge, nb = 5, 10  # 50 ms, +-100 ms
    dips = 0
    for i in range(edge, n - edge):
        neigh = np.concatenate([db[max(0, i - nb):i], db[i + 1:i + 1 + nb]])
        med = float(np.median(neigh))
        if med > -50.0 and db[i] < med - 20.0:
            dips += 1
    d2 = np.abs(np.diff(mono, n=2))
    g = FS // 1000
    m = len(d2) // g
    peaks = d2[: m * g].reshape(m, g).max(axis=1)
    peaks = peaks[edge * 10:m - edge * 10]  # same 50 ms edges
    med = float(np.median(peaks))
    click = float(peaks.max() / med) if med > 0 else float("inf")
    return {"clipped": clipped, "dips": dips, "click_ratio": click}


def main():
    pub, truth_path, out = sys.argv[1], sys.argv[2], sys.argv[3]
    truth = json.load(open(truth_path, encoding="utf-8"))
    windows = [w for w in truth["blind"] if w["kind"] != "catch"]
    res = {w["id"]: measures(read(f"{pub}/{w['id']}.wav")) | {"kind": w["kind"]} for w in windows}
    controls = {k: v for k, v in res.items() if k not in TARGETS}
    max_dips = max(v["dips"] for v in controls.values())
    max_click = max(v["click_ratio"] for v in controls.values())
    verdict = {}
    for t in TARGETS:
        v = res[t]
        reasons = []
        if v["clipped"] > 0:
            reasons.append("M1 clipped samples")
        if v["dips"] > max_dips:
            reasons.append("M2 dips above every control")
        if v["click_ratio"] > max_click:
            reasons.append("M3 click ratio above every control")
        verdict[t] = {"anomalous": bool(reasons), "reasons": reasons} | v
    report = {"rule": "progress.md, M2.5.6 P3", "controls": len(controls), "control_max_dips": max_dips,
              "control_max_click_ratio": max_click,
              "control_click_ratio_median": float(np.median([v["click_ratio"] for v in controls.values()])),
              "targets": verdict, "all_windows": res}
    json.dump(report, open(out, "w", encoding="utf-8"), indent=2)
    for t, v in verdict.items():
        print(t, "ANOMALOUS" if v["anomalous"] else "ok", v["clipped"], v["dips"], round(v["click_ratio"], 1), v["reasons"])
    print("controls", len(controls), "max dips", max_dips, "max click", round(max_click, 1))


if __name__ == "__main__":
    main()
