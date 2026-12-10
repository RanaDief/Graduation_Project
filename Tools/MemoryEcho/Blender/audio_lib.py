import math, random, struct, wave
RATE = 44100
class Track:
    def __init__(self, seconds):
        self.n = int(seconds * RATE); self.L = [0.0] * self.n; self.R = [0.0] * self.n
    def add(self, start, samples, gain=1.0, pan=0.0):
        i0 = int(start * RATE); gl = gain * (1 - max(0, pan)); gr = gain * (1 + min(0, pan))
        for k, s in enumerate(samples):
            i = i0 + k
            if 0 <= i < self.n:
                self.L[i] += s * gl; self.R[i] += s * gr
    def write(self, path, peak=0.85):
        m = max(max(abs(x) for x in self.L), max(abs(x) for x in self.R)) or 1
        with wave.open(path, 'wb') as w:
            w.setnchannels(2); w.setsampwidth(2); w.setframerate(RATE)
            fr = bytearray()
            for a, b in zip(self.L, self.R):
                fr += struct.pack('<hh', int(a / m * peak * 32767), int(b / m * peak * 32767))
            w.writeframes(bytes(fr))
def env(n, attack, release, i):
    t = i / RATE; T = n / RATE
    a = min(1, t / attack) if attack > 0 else 1
    r = min(1, (T - t) / release) if release > 0 else 1
    return max(0, a) * max(0, r)
def noise(seconds, lp=0.1, seed=1):
    rnd = random.Random(seed); n = int(seconds * RATE); y = 0; out = []
    for i in range(n):
        y += lp * (rnd.uniform(-1, 1) - y); out.append(y)
    return out
def tone(seconds, f, wave_='sin', fm=None):
    n = int(seconds * RATE); out = []; ph = 0
    for i in range(n):
        t = i / RATE; ff = f(t) if callable(f) else f
        ph += 2 * math.pi * ff / RATE
        if wave_ == 'sin': out.append(math.sin(ph))
        elif wave_ == 'sq': out.append(math.tanh(3 * math.sin(ph)))
    return out
def shape(samples, attack, release):
    n = len(samples); return [s * env(n, attack, release, i) for i, s in enumerate(samples)]
def decay(samples, tau):
    return [s * math.exp(-(i / RATE) / tau) for i, s in enumerate(samples)]
def click(seed=1, f=2500, tau=0.006):
    rnd = random.Random(seed)
    return [(rnd.uniform(-1, 1) * 0.6 + math.sin(2 * math.pi * f * i / RATE)) * math.exp(-i / RATE / tau) for i in range(int(0.05 * RATE))]
