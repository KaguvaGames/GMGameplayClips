"""Opens the videos that the self-test saved with another program (PyAV = FFmpeg) and checks what is in them.

    pip install av numpy
    python tools/check_clips.py <folder with gmgameplayclips_autotest_*.mp4 and the log (any file with the CLIP lines)> [--late <ms>]

The picture of the self-test says by itself when it was drawn: a row of 26 cells is a clock in milliseconds. So this program knows
for every picture of a video if it is the right one at the right time, if it stands on its feet, and if the colours are right. Every
second a white box flashes and a beep of 1000 Hz starts in the same frame: that tells how far sound and picture are apart.
"""
import glob, json, os, sys

import av
import numpy as np

CORNERS = {"top left": (0.2, 0.25, (200, 40, 40)), "top right": (0.8, 0.25, (40, 180, 60)), "bottom left": (0.15, 0.9, (40, 70, 200)), "bottom right": (0.85, 0.9, (220, 210, 60))}
good = bad = 0


def check(name, ok, detail=""):
    global good, bad
    good += bool(ok)
    bad += not ok
    if not ok:
        print("FAIL %s: %s" % (name, detail))
    return ok


def facts_in(folder):
    out = {}
    for p in glob.glob(os.path.join(folder, "*")):
        if not p.endswith((".txt", ".log")):
            continue
        for line in open(p, encoding="utf-8", errors="replace"):
            at = line.find("CLIP {")
            if at >= 0:
                f = json.JSONDecoder().raw_decode(line[at + 5:])[0]
                out[f["file"]] = f
    return out


def rgb(frame):
    """The colours as a player shows them: BT.709"""
    full = frame.format.name == "yuvj420p" or int(frame.color_range) == 2    # some encoders use 0 .. 255, and the file says so
    f = frame if frame.format.name in ("yuv420p", "yuvj420p") else frame.reformat(format="yuv420p")
    planes = []
    for p, s in zip(f.planes, (1, 2, 2)):
        a = np.frombuffer(p, np.uint8).reshape(-1, p.line_size)[: f.height // s, : f.width // s].astype(np.float32)
        if full:
            a = a * 219 / 255 + 16 if s == 1 else (a - 128) * 224 / 255 + 128
        planes.append(a)
    return planes


def spot(planes, x, y, w=0.03, h=0.04):
    def mean(p):
        hh, ww = p.shape
        a, b = int((x - w / 2) * ww), int((x + w / 2) * ww) + 1
        c, d = int((y - h / 2) * hh), int((y + h / 2) * hh) + 1
        return float(p[c:d, a:b].mean())
    l, u, v = (mean(planes[0]) - 16) * 255 / 219, (mean(planes[1]) - 128) * 255 / 224, (mean(planes[2]) - 128) * 255 / 224
    return l + 1.5748 * v, l - 0.1873 * u - 0.4681 * v, l + 1.8556 * u


def clip(path, fact, late):
    name = os.path.basename(path).replace("gmgameplayclips_autotest_", "").replace(".mp4", "")
    with av.open(path) as c:
        vs = c.streams.video[0]
        info = (vs.codec_context.name, vs.codec_context.width, vs.codec_context.height)
        a = c.streams.audio[0] if c.streams.audio else None
        pictures, clock, flash, worst = [], [], [], 0
        bars = fact.get("bars", 0)
        inner = (0.0, 1.0)
        if bars:    # a wide picture in a tall video: black above and below
            part = info[1] / (640 / 480) / info[2]    # the self-test records a surface of 640 x 480 there
            inner = (0.5 - part / 2, 0.5 + part / 2)
        place = lambda y: inner[0] + (inner[1] - inner[0]) * y
        size = inner[1] - inner[0]
        for frame in c.decode(vs):
            p = rgb(frame)
            pictures.append(float(frame.pts * vs.time_base))
            bits = [spot(p, (i + 0.5) / 26, place(0.5), 0.012, 0.04 * size)[1] > 128 for i in range(26)]
            ms = 0
            for b in bits[2:]:
                ms = ms * 2 + b
            clock.append(ms if bits[0] and not bits[1] else None)
            flash.append(spot(p, 0.5, place(0.19), 0.05, 0.08 * size)[1] > 128)
            for _, (x, y, want) in CORNERS.items():
                worst = max(worst, max(abs(g - w) for g, w in zip(spot(p, x, place(y), 0.03, 0.04 * size), want)))
            if bars:
                worst = max(worst, max(abs(v) for v in spot(p, 0.5, inner[0] / 2)), max(abs(v) for v in spot(p, 0.5, 1 - inner[0] / 2)))
    n = len(pictures)
    if not check(name + " has pictures", n > 0):
        return
    check(name + " size", info[1:] == (fact["width"], fact["height"]), info)
    simple = fact.get("simple")    # MediaRecorder leaves out pictures, at 60 a second up to half of them, and doesn't tell
    check(name + " number of pictures", n == fact["frames"] or simple and 0.4 * fact["frames"] <= n <= 1.05 * fact["frames"] + 2, "%d, the extension says %d" % (n, fact["frames"]))
    check(name + " starts at 0", abs(pictures[0]) < 0.001, pictures[0])
    step = 1 / fact["fps"]
    check(name + " length", abs(pictures[-1] + step - fact["seconds"]) < (0.15 if simple else 0.02), "%.3f, the extension says %.3f" % (pictures[-1] + step, fact["seconds"]))
    check(name + " every picture can be read, right way up", None not in clock, "%d can't" % clock.count(None))
    check(name + " colours", worst < 12, "off by %.1f of 255" % worst)
    if None in clock:
        return
    t = np.array(pictures) * 1000
    k = np.array(clock, float)
    jumps = np.diff(k)
    check(name + " pictures go forward", (jumps > 0).all() or simple and (jumps >= 0).all(), jumps.min() if len(jumps) else 0)
    cut = fact.get("cut", 0)
    slow = max(0, fact.get("game_ms", 16) - 34)    # a game that is slower than its video: how much longer one of its frames takes
    hitch = max(slow, fact.get("longest_ms", 16) - 34)    # its longest frame: the picture on the screen is that old when it is recorded
    if cut:
        at = int(jumps.argmax())
        check(name + " the pause is cut out", abs(jumps[at] - cut) < 250 + 2 * slow and np.diff(t)[at] < 120 + 2 * slow, "%.0f ms, want %d" % (jumps[at], cut))
        k[at + 1:] -= jumps[at] - np.diff(t)[at]
    off = k - t
    off -= np.median(off)
    check(name + " pictures come at the right time", np.percentile(np.abs(off), 95) < 25 + slow and np.abs(off).max() < 70 + hitch + (40 if simple else 0), "95 %% within %.0f ms, worst %.0f" % (np.percentile(np.abs(off), 95), np.abs(off).max()))
    drift = (off[-n // 4:].mean() - off[: max(1, n // 4)].mean()) if n > 40 else 0
    check(name + " no drift", abs(drift) < 25 + slow / 2, drift)

    text = "%-10s %s %dx%d, %3d pictures, %.2f s, colours off by %.1f, time off by %.0f ms" % (name, info[0], info[1], info[2], n, pictures[-1] + step, worst, np.abs(off).max())
    if not fact["sound"]:
        check(name + " has no sound track", a is None or fact.get("silent"), "it has one")
        print(text)
        return
    if not check(name + " has a sound track", a is not None):
        return
    with av.open(path) as c:
        a = c.streams.audio[0]
        rate, parts, first = a.codec_context.sample_rate, [], None
        for frame in c.decode(a):
            d = frame.to_ndarray().astype(np.float32)
            if not frame.format.is_planar:
                d = d.reshape(-1, frame.layout.nb_channels).T
            if d.dtype != np.float32 or abs(d).max() > 2:
                d = d / 32768
            at = int(round(float(frame.pts * a.time_base) * rate))
            if first is None:
                first = at
            parts.append(d.mean(axis=0))
        s = np.concatenate(parts)
        if first < 0:
            s = s[-first:]
            first = 0
    length = (first + len(s)) / rate
    check(name + " sound is as long as the picture", abs(length - (pictures[-1] + step)) < 0.15, "%.3f against %.3f" % (length, pictures[-1] + step))
    if fact.get("muted"):    # the game played at volume 0 (real phones): the track is there, its beeps can't be
        check(name + " sound is silent", np.abs(s).max() < 0.01, np.abs(s).max())
        print(text + ", silent sound track %.2f s" % length)
        return
    # where beeps start: the loudness of the 1000 Hz tone in pieces of 1 ms
    m = rate // 1000
    env = np.abs(s[: len(s) // m * m].reshape(-1, m)).max(axis=1)
    loud = env > max(0.05, env.max() * 0.3)
    starts = [i for i in range(40, len(loud)) if loud[i] and not loud[i - 40: i].any()]
    boxes = [pictures[i] * 1000 for i in range(1, n) if flash[i] and not flash[i - 1]]
    pairs = []
    for b in boxes:
        near = [first / m + x - b for x in starts if abs(first / m + x - b) < 400]
        if near:
            pairs.append(min(near, key=abs))
    if not cut and name != "hardware" or pairs:
        check(name + " has beeps", len(pairs) >= (len(boxes) - 1 if simple else max(1, len(boxes) - 1)), "%d of %d" % (len(pairs), len(boxes)))
    if pairs:
        mid = float(np.median(pairs))
        check(name + " sound and picture together", -60 - late - slow * 1.5 <= mid <= 60 + late, "%.0f ms: %s" % (mid, [round(p) for p in pairs]))
        text += ", sound %+.0f ms (%s)" % (mid, " ".join("%+.0f" % p for p in pairs))
        # the beep is 100 ms of 1000 Hz. One that a pause cut short can't be measured
        whole = [x for x in starts if loud[x + 5: x + 85].mean() > 0.9] or starts
        at = whole[len(whole) // 2] * m
        piece = s[at + 10 * m: at + 80 * m]
        if len(piece) == 70 * m:
            f = np.abs(np.fft.rfft(piece * np.hanning(len(piece))))
            hz = f.argmax() * rate / len(piece)
            check(name + " pitch", abs(hz - 1000) < 20, hz)
    print(text + ", peak %.2f" % np.abs(s).max())


def main():
    folder = sys.argv[1]
    late = int(sys.argv[sys.argv.index("--late") + 1]) if "--late" in sys.argv else 0
    facts = facts_in(folder)
    print("%d clips" % len(facts))
    check("there are clips", facts)
    for name, fact in facts.items():
        path = os.path.join(folder, name)
        if "last1" in name:
            continue    # the self-test deletes that one
        if check(name + " is there", os.path.exists(path)):
            clip(path, fact, late)
    print("RESULT=%s passed=%d failed=%d" % ("PASS" if not bad else "FAIL", good, bad))
    sys.exit(bool(bad))


if __name__ == "__main__":
    main()
