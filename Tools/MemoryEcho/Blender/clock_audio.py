import os
import sys, math, random
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from audio_lib import *
OUT = os.environ.get('MEMORY_RENDER_OUT', '/tmp/wwns_memory_renders')
T = Track(11.0)
# rain and engine while driving
rain = noise(4.7, lp=0.35, seed=3); hi = [rain[i] - rain[i - 1] if i else 0 for i in range(len(rain))]
T.add(0, shape([0.5 * a + 0.5 * b for a, b in zip(rain, hi)], 0.3, 0.15), 0.22)
T.add(0, shape(tone(4.6, lambda t: 52 + 3 * math.sin(t * 2.1)), 0.3, 0.1), 0.25)
T.add(0, shape(tone(4.6, lambda t: 104 + 5 * math.sin(t * 1.3)), 0.3, 0.1), 0.08)
# horn of the oncoming car, rising as it nears
h = [a + 0.8 * b for a, b in zip(tone(1.0, lambda t: 415 * (1 + 0.04 * t), 'sq'), tone(1.0, lambda t: 523 * (1 + 0.04 * t), 'sq'))]
T.add(3.45, [s * (i / len(h)) ** 1.5 for i, s in enumerate(h)], 0.30)
# tyre screech
scr = tone(0.75, lambda t: 2400 + 500 * math.sin(t * 37) + 300 * math.sin(t * 113))
scr2 = tone(0.75, lambda t: 3150 + 400 * math.sin(t * 29))
nz = noise(0.75, lp=0.6, seed=9)
T.add(3.85, shape([0.5 * a + 0.35 * b + 0.5 * c for a, b, c in zip(scr, scr2, nz)], 0.15, 0.03), 0.35)
# impact: crunch, thump and glass
T.add(4.55, decay(noise(1.2, lp=0.5, seed=5), 0.18), 1.0)
T.add(4.55, decay(tone(0.8, lambda t: 70 - 30 * t), 0.22), 1.0)
rnd = random.Random(2)
for _ in range(30):
    T.add(4.6 + rnd.random() ** 1.5 * 1.0, decay(tone(0.3, rnd.uniform(2800, 7000)), rnd.uniform(0.02, 0.07)), rnd.uniform(0.05, 0.2), rnd.uniform(-0.7, 0.7))
# ringing in the ears, then silence
T.add(4.7, shape(tone(2.6, 3700), 0.3, 1.6), 0.07)
T.add(4.7, shape(noise(2.6, lp=0.02, seed=4), 0.5, 1.5), 0.25)
# the clock: ticks running backwards, slowing, one last hard tick when it stops
t = 7.3; gap = 0.07
while t < 9.35:
    T.add(t, click(int(t * 100), 2300), 0.35); t += gap; gap *= 1.11
T.add(9.42, click(77, 1800, 0.012), 0.9)
T.add(9.42, decay(tone(0.6, 180), 0.15), 0.3)
T.write(os.path.join(OUT, 'clock.wav'))
