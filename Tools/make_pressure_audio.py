import os
import sys
import wave

import numpy as np

RATE = 44100
OUT = sys.argv[1] if len(sys.argv) > 1 else "."


def shaped_noise(samples, bands, seed):
    rng = np.random.default_rng(seed)
    spectrum = np.fft.rfft(rng.standard_normal(samples))
    freqs = np.fft.rfftfreq(samples, 1.0 / RATE)
    gain = np.zeros_like(freqs)
    for low, high, level in bands:
        centre = np.sqrt(low * high)
        width = np.log(high / low) / 2.0
        gain += level * np.exp(-0.5 * (np.log(np.maximum(freqs, 1.0) / centre) / width) ** 2)
    out = np.fft.irfft(spectrum * gain, samples)
    return out / np.max(np.abs(out))


def write(name, signal, peak_db):
    signal = signal / np.max(np.abs(signal)) * 10.0 ** (peak_db / 20.0)
    path = os.path.join(OUT, name + ".wav")
    with wave.open(path, "wb") as f:
        f.setnchannels(1)
        f.setsampwidth(2)
        f.setframerate(RATE)
        f.writeframes((signal * 32767.0).astype("<i2").tobytes())
    seam = abs(float(signal[0] - signal[-1]))
    print("%s: %.2f s, peak %.1f dB, rms %.1f dB, loop seam %.4f" % (
        name, len(signal) / RATE, peak_db, 20 * np.log10(np.sqrt(np.mean(signal ** 2))), seam))


def thump(seconds, f_start, f_end, decay):
    t = np.arange(int(seconds * RATE)) / RATE
    freq = f_end + (f_start - f_end) * np.exp(-t / (seconds * 0.25))
    phase = 2 * np.pi * np.cumsum(freq) / RATE
    attack = np.minimum(t / 0.006, 1.0)
    return np.sin(phase) * attack * np.exp(-t / decay)


def heartbeat():
    beats = 8
    bpm = 70.0
    beat = 60.0 / bpm
    samples = int(round(beats * beat * RATE))
    out = np.zeros(samples)
    lub = thump(0.22, 78.0, 44.0, 0.055)
    dub = thump(0.18, 92.0, 52.0, 0.040)
    levels = [1.0, 0.94, 0.98, 0.92, 1.0, 0.95, 0.97, 0.93]
    for i in range(beats):
        for sound, offset, level in ((lub, 0.02, 1.0), (dub, 0.02 + 0.30, 0.62)):
            start = int(round((i * beat + offset) * RATE))
            idx = (start + np.arange(len(sound))) % samples
            out[idx] += sound * level * levels[i]
    body = shaped_noise(samples, [(30.0, 90.0, 1.0)], 7) * 0.02
    return out + body


def breathing():
    cycles = 3
    cycle = 3.6
    samples = int(round(cycles * cycle * RATE))
    t = np.arange(samples) / RATE
    inhale = shaped_noise(samples, [(700.0, 2600.0, 1.0), (2600.0, 6000.0, 0.25)], 11)
    exhale = shaped_noise(samples, [(250.0, 1100.0, 1.0), (1100.0, 3200.0, 0.35)], 12)
    env_in = np.zeros(samples)
    env_out = np.zeros(samples)
    depth = [1.0, 0.9, 0.96]
    for i in range(cycles):
        local = t - i * cycle
        a = (local >= 0.10) & (local < 1.40)
        env_in[a] = depth[i] * np.sin(np.pi * (local[a] - 0.10) / 1.30) ** 2
        b = (local >= 1.60) & (local < 3.40)
        x = (local[b] - 1.60) / 1.80
        env_out[b] = depth[i] * np.sin(np.pi * x ** 0.7) ** 1.5
    return inhale * env_in * 0.8 + exhale * env_out


def distortion():
    seconds = 12.0
    samples = int(seconds * RATE)
    t = np.arange(samples) / RATE
    rumble = shaped_noise(samples, [(28.0, 70.0, 1.0), (70.0, 160.0, 0.35)], 21)
    hiss = shaped_noise(samples, [(1800.0, 5200.0, 1.0)], 22)
    swell = 0.75 + 0.25 * np.sin(2 * np.pi * t / seconds * 2.0)
    flutter = 0.6 + 0.4 * np.sin(2 * np.pi * t / seconds * 5.0 + 1.0) ** 2
    ring = np.zeros(samples)
    for cycles, level in ((int(3150 * seconds), 1.0), (int(3150 * seconds) + 9, 0.8), (int(4720 * seconds), 0.35)):
        ring += level * np.sin(2 * np.pi * cycles * t / seconds)
    ring *= 0.5 + 0.5 * np.sin(2 * np.pi * t / seconds * 3.0 + 0.4)
    return rumble * swell + hiss * flutter * 0.10 + ring * 0.035


os.makedirs(OUT, exist_ok=True)
write("SW_Pressure_Heartbeat_Loop", heartbeat(), -3.0)
write("SW_Pressure_Breathing_Loop", breathing(), -6.0)
write("SW_Pressure_Distortion_Loop", distortion(), -6.0)
