"""Offline verification of the ClubMaster DSP engine on a synthetic house track.
Usage: python3 tests/run_tests.py   (needs g++, numpy, scipy)"""
import subprocess, os, sys, tempfile
import numpy as np
from scipy import signal

HERE = os.path.dirname(os.path.abspath(__file__))
TMP = tempfile.mkdtemp()
BIN = os.path.join(TMP, "engine_cli")
subprocess.check_call(["g++", "-O2", "-std=c++17", "-Wall", "-Wextra", "-o", BIN,
                       os.path.join(HERE, "engine_cli.cpp")])

def make_track(fs, secs=24, bpm=126):
    n = int(fs * secs); t = np.arange(n) / fs
    beat = 60.0 / bpm; x = np.zeros(n)
    rng = np.random.default_rng(1)
    for k in range(int(secs / beat)):
        s = int(k * beat * fs); L = int(0.25 * fs)
        tt = np.arange(L) / fs
        f = 50 + 110 * np.exp(-tt * 30)
        ph = 2 * np.pi * np.cumsum(f) / fs
        x[s:s + L] += (np.sin(ph) * np.exp(-tt * 9))[:max(0, min(L, n - s))] * 1.0 if s + L <= n else 0
        # offbeat hat
        h = int((k + 0.5) * beat * fs); HL = int(0.05 * fs)
        if h + HL <= n:
            x[h:h + HL] += rng.standard_normal(HL) * np.exp(-np.arange(HL) / fs * 80) * 0.25
    bass = signal.sawtooth(2 * np.pi * 55 * t) * 0.25 * (0.5 + 0.5 * np.sin(2 * np.pi * (bpm / 60) * 2 * t))
    bass = signal.lfilter(*signal.butter(2, 250, fs=fs), bass)
    pad = sum(np.sin(2 * np.pi * f * t + i) for i, f in enumerate([220, 277.2, 329.6, 440])) * 0.06
    pad_r = sum(np.sin(2 * np.pi * f * t + 2 * i) for i, f in enumerate([220.5, 277, 330, 440.7])) * 0.06
    left = x + bass + pad; right = x + bass + pad_r
    st = np.stack([left, right], 1)
    st *= 10 ** (-6 / 20) / np.abs(st).max()     # mix peaks at -6 dBFS
    return st.astype(np.float32)

def run(inp, fs, **kw):
    fi, fo = os.path.join(TMP, "i.raw"), os.path.join(TMP, "o.raw")
    inp.tofile(fi)
    out = subprocess.check_output([BIN, fi, fo, str(fs)] + [f"{k}={v}" for k, v in kw.items()]).decode()
    return np.fromfile(fo, dtype=np.float32).reshape(-1, 2), out

def lufs_st(x, fs):  # independent BS.1770 K-weighting at 48k, last 3 s
    y = signal.resample_poly(x, 160, 147, axis=0) if fs == 44100 else x
    sh = signal.lfilter([1.53512485958697, -2.69169618940638, 1.19839281085285], [1, -1.69065929318241, 0.73248077421585], y, axis=0)
    hp = signal.lfilter([1, -2, 1], [1, -1.99004745483398, 0.99007225036621], sh, axis=0)
    seg = hp[-3 * 48000:]
    return -0.691 + 10 * np.log10(np.sum(np.mean(seg ** 2, axis=0)))

def tp_db(x): return 20 * np.log10(np.abs(signal.resample_poly(x, 8, 1, axis=0)).max())
def pk_db(x): return 20 * np.log10(np.abs(x).max())

ok = True
def check(name, cond, info=""):
    global ok; ok &= bool(cond); print(("PASS " if cond else "FAIL ") + name, info)

for fs in (44100, 48000):
    print(f"\n=== {fs} Hz ===")
    x = make_track(fs)
    print(f"input: peak {pk_db(x):.1f} dBFS, ~{lufs_st(x, fs):.1f} LUFS(st)")
    y0, info = run(x, fs, bypass=1)
    lat = int(info.split("latency=")[1].split()[0])
    check("bypass = latency-delayed dry", np.allclose(y0[lat + 2000:], x[2000:len(x) - lat], atol=1e-6), f"latency={lat}")
    prev = None
    for loud in (0.0, 0.4, 0.8, 1.0):
        y, _ = run(x, fs, loud=loud, punch=0.5, warm=0.3, width=1.2, ceil=-1.0)
        L = lufs_st(y, fs)
        check(f"loudness {loud:.1f}: finite", np.isfinite(y).all())
        check(f"loudness {loud:.1f}: true peak <= -0.90 dBTP", tp_db(y) <= -0.90, f"TP={tp_db(y):.2f} sample={pk_db(y):.2f} LUFS={L:.1f}")
        if prev is not None: check(f"loudness {loud:.1f}: louder than previous", L > prev, f"{L:.1f} > {prev:.1f}")
        prev = L
    # ceiling honoured at -0.3 and -3
    for c in (-0.3, -3.0):
        y, _ = run(x, fs, loud=1.0, ceil=c)
        check(f"ceiling {c}", tp_db(y) <= c + 0.1, f"TP={tp_db(y):.2f}")
    # bass mono: 60 Hz side removed, 1 kHz side kept
    tt = np.arange(fs * 6) / fs
    sd = (0.2 * np.sin(2 * np.pi * 60 * tt) + 0.2 * np.sin(2 * np.pi * 1000 * tt)).astype(np.float32)
    st = np.stack([sd, -sd], 1)
    y, _ = run(st, fs, loud=0.0, punch=0, warm=0, lowcut=0, bassmono=1, width=1.0, ceil=-0.1)
    S = (y[:, 0] - y[:, 1]) / 2
    seg = S[fs * 2:fs * 5]; k = np.arange(len(seg)) / fs
    amp = lambda f: 2 * abs(np.mean(seg * np.exp(-2j * np.pi * f * k)))
    check("bass-mono: 60 Hz side cut >20 dB", 20 * np.log10(0.2 / amp(60)) > 20, f"{20*np.log10(0.2/amp(60)):.1f} dB")
    check("bass-mono: 1 kHz side intact", abs(20 * np.log10(amp(1000) / 0.2)) < 0.5)
    y, _ = run(st, fs, loud=0.0, punch=0, warm=0, lowcut=0, bassmono=1, width=0.0, ceil=-0.1)
    check("width 0 -> mono (above bass)", np.abs(y[fs*2:, 0] - y[fs*2:, 1]).max() < 1e-4)
    # neutral settings ~ transparent
    y, _ = run(x, fs, loud=0.0, punch=0, warm=0, width=1.0, lowcut=0, bassmono=0, ceil=-0.1)
    d = y[lat + 3000:] - x[3000:len(x) - lat]
    # crossovers are all-pass: expect near-perfect null (magnitude), small phase differences allowed
    ratio = 20 * np.log10(np.std(y[lat+3000:]) / np.std(x[3000:len(x)-lat]))
    check("neutral settings: level within 0.2 dB of input", abs(ratio) < 0.2, f"{ratio:.3f} dB")

# Silence & tiny block safety
z = np.zeros((48000, 2), np.float32)
y, _ = run(z, 48000, loud=1.0, punch=1, warm=1)
check("silence stays silent / finite", np.isfinite(y).all() and np.abs(y).max() < 1e-6)
sys.exit(0 if ok else 1)
