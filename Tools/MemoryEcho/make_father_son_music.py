"""Synthesises the music for the father-and-son memory echo.

A soft music-box lullaby over a warm pad, 24 seconds to match the scene, fading
out over the last 3 s while the darkness closes over it. Pure standard library, no
samples, so the result is reproducible and has no licensing questions.

    python3 Tools/MemoryEcho/make_father_son_music.py OUT.wav

Import the WAV as /Game/Audio/Music/SW_Memory_FatherSon (the scene script
Tools/MemoryEcho/build_father_son_memory.py does that).
"""
import math
import random
import struct
import sys
import wave

RATE = 44100
LENGTH = 24.0
BEAT = 0.75          # 80 bpm
BAR = 4 * BEAT       # 3 s

# Note names to MIDI numbers.
NAMES = {'C': 0, 'D': 2, 'E': 4, 'F': 5, 'G': 7, 'A': 9, 'B': 11}


def midi(name):
    """'F4', 'Bb3', 'C#5' -> MIDI number."""
    letter, rest = name[0], name[1:]
    shift = 0
    while rest and rest[0] in 'b#':
        shift += -1 if rest[0] == 'b' else 1
        rest = rest[1:]
    return 12 * (int(rest) + 1) + NAMES[letter] + shift


def freq(m):
    return 440.0 * 2 ** ((m - 69) / 12.0)


# Eight bars in F major: F  C/E  Dm  Bb | F  C  Bb  F
CHORDS = [
    ['F3', 'A3', 'C4'], ['E3', 'G3', 'C4'], ['D3', 'F3', 'A3'], ['Bb2', 'D3', 'F3'],
    ['F3', 'A3', 'C4'], ['C3', 'E3', 'G3'], ['Bb2', 'D3', 'F3'], ['F3', 'A3', 'C4'],
]

# (bar, beat, note, beats held) for the music box.
MELODY = [
    (0, 0, 'C5', 1), (0, 1, 'A4', 1), (0, 2, 'F4', 1.5), (0, 3.5, 'G4', 0.5),
    (1, 0, 'A4', 1), (1, 1, 'G4', 1), (1, 2, 'E4', 2),
    (2, 0, 'F4', 1), (2, 1, 'A4', 1), (2, 2, 'D5', 1.5), (2, 3.5, 'C5', 0.5),
    (3, 0, 'Bb4', 1), (3, 1, 'A4', 1), (3, 2, 'G4', 2),
    (4, 0, 'C5', 1), (4, 1, 'A4', 1), (4, 2, 'F5', 1.5), (4, 3.5, 'E5', 0.5),
    (5, 0, 'D5', 1), (5, 1, 'C5', 1), (5, 2, 'G4', 2),
    (6, 0, 'F4', 1), (6, 1, 'G4', 1), (6, 2, 'A4', 1), (6, 3, 'Bb4', 1),
    (7, 0, 'A4', 1.5), (7, 1.5, 'G4', 0.5), (7, 2, 'F4', 4),
]


def add_music_box(buf, start, f, gain):
    """A plucked metal tine: bright attack, long ringing decay."""
    partials = [(1.0, 1.0, 1.6), (2.0, 0.28, 0.7), (3.01, 0.10, 0.35), (4.17, 0.05, 0.2)]
    n0 = int(start * RATE)
    n1 = min(len(buf), n0 + int(4.0 * RATE))
    for n in range(n0, n1):
        t = (n - n0) / RATE
        attack = min(1.0, t / 0.004)
        s = 0.0
        for ratio, amp, tau in partials:
            s += amp * math.exp(-t / tau) * math.sin(2 * math.pi * f * ratio * t)
        buf[n] += gain * attack * s


def add_pad(buf_l, buf_r, start, length, notes, gain):
    """Warm, slow-swelling chord; slightly detuned left and right."""
    n0 = int(start * RATE)
    n1 = min(len(buf_l), n0 + int((length + 1.2) * RATE))
    fs = [freq(midi(x)) for x in notes]
    for n in range(n0, n1):
        t = (n - n0) / RATE
        env = min(1.0, t / 0.9) * (1.0 if t < length else math.exp(-(t - length) / 0.4))
        l = r = 0.0
        for f in fs:
            l += math.sin(2 * math.pi * f * 0.998 * t) + 0.25 * math.sin(2 * math.pi * f * 2 * t)
            r += math.sin(2 * math.pi * f * 1.002 * t) + 0.25 * math.sin(2 * math.pi * f * 2 * t)
        buf_l[n] += gain * env * l
        buf_r[n] += gain * env * r


def main(out_path):
    total = int(LENGTH * RATE)
    left = [0.0] * total
    right = [0.0] * total
    box = [0.0] * total

    for i, chord in enumerate(CHORDS):
        add_pad(left, right, i * BAR, BAR, chord, 0.028)

    random.seed(7)
    for bar, beat, note, _held in MELODY:
        start = bar * BAR + beat * BEAT + random.uniform(-0.008, 0.008)   # a little human
        add_music_box(box, start, freq(midi(note)), 0.22)

    # A last high F to close.
    add_music_box(box, 8 * BAR, freq(midi('F5')), 0.16)

    # Short room echo on the music box, panned a little each way.
    d1, d2 = int(0.23 * RATE), int(0.37 * RATE)
    for n in range(total):
        b = box[n]
        e1 = box[n - d1] if n >= d1 else 0.0
        e2 = box[n - d2] if n >= d2 else 0.0
        left[n] += b + 0.22 * e1 + 0.10 * e2
        right[n] += b + 0.10 * e1 + 0.22 * e2

    # Fade in over 1.5 s and out over the last 3 s, then normalise.
    for n in range(total):
        t = n / RATE
        g = min(1.0, t / 1.5) * min(1.0, (LENGTH - t) / 3.0)
        left[n] *= g
        right[n] *= g
    peak = max(max(abs(x) for x in left), max(abs(x) for x in right), 1e-9)
    scale = 0.6 / peak

    with wave.open(out_path, 'wb') as w:
        w.setnchannels(2)
        w.setsampwidth(2)
        w.setframerate(RATE)
        frames = bytearray()
        for l, r in zip(left, right):
            frames += struct.pack('<hh', int(l * scale * 32767), int(r * scale * 32767))
        w.writeframes(bytes(frames))


if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'SW_Memory_FatherSon.wav')
