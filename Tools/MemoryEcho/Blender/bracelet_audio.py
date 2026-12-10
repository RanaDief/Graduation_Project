import os
import sys, math
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from audio_lib import *
OUT = os.environ.get('MEMORY_RENDER_OUT', '/tmp/wwns_memory_renders')
D = 10.5
T = Track(D)
# room tone
T.add(0, shape(noise(D, lp=0.015, seed=1), 1.0, 1.0), 0.6)
T.add(0, shape(tone(D, 60), 1.0, 1.0), 0.03)
# heart monitor, muffled at first (far away, on the floor), clear by the bed
t = 0.4
while t < D - 0.3:
    near = 0.35 if t < 5.0 else 1.0
    T.add(t, shape(tone(0.11, 988), 0.005, 0.03), 0.18 * near)
    t += 0.86
# ventilator: slow breaths in and out
for start in (5.3, 9.0):
    T.add(start, shape(noise(1.6, lp=0.08, seed=int(start * 10)), 0.7, 0.8), 0.5)
    T.add(start + 1.8, shape(noise(1.2, lp=0.05, seed=int(start * 7)), 0.3, 0.8), 0.35)
# a low swell into the cut to the bed
T.add(3.8, shape(tone(1.4, lambda x: 90 + 40 * x), 1.2, 0.15), 0.25)
T.add(3.8, shape(noise(1.4, lp=0.2, seed=8), 1.3, 0.1), 0.25)
# heartbeat under the second shot
t = 5.1
while t < D - 0.5:
    for o, g in ((0, 1.0), (0.22, 0.6)):
        T.add(t + o, decay(tone(0.25, lambda x: 55 - 15 * x), 0.06), 0.35 * g)
    t += 0.86
T.write(os.path.join(OUT, 'bracelet.wav'))
