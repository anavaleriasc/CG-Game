#!/usr/bin/env python3
"""Procedural SFX WAV generator for Pega Toto! (16-bit PCM, 44100 Hz, mono).

Generates clean, warm, cozy-cartoon sound effects using only Python's standard
library so the repository has zero external audio generation dependencies.
"""

import math
import os
import random
import struct
import wave

SAMPLE_RATE = 44100
OUTPUT_DIR = os.path.join("assets", "audio")


def clamp_sample(x):
    if x > 1.0:
        return 1.0
    if x < -1.0:
        return -1.0
    return x


def write_wav_mono(filename, samples):
    os.makedirs(OUTPUT_DIR, exist_ok=True)
    path = os.path.join(OUTPUT_DIR, filename)
    # Apply tiny 3ms fade-in/fade-out to avoid clicks
    fade_len = min(len(samples) // 4, int(SAMPLE_RATE * 0.003))
    out = []
    for i, s in enumerate(samples):
        env = 1.0
        if fade_len > 0:
            if i < fade_len:
                env = float(i) / float(fade_len)
            elif i >= len(samples) - fade_len:
                env = float(len(samples) - 1 - i) / float(fade_len)
        val = int(round(clamp_sample(s * env) * 32767.0))
        out.append(struct.pack("<h", val))

    with wave.open(path, "wb") as wf:
        wf.setnchannels(1)
        wf.setsampwidth(2)
        wf.setframerate(SAMPLE_RATE)
        wf.writeframes(b"".join(out))
    return path


def synth_samples(duration, fn):
    total = int(round(duration * SAMPLE_RATE))
    return [fn(float(i) / float(SAMPLE_RATE), duration) for i in range(total)]


def gen_ui_navigate():
    # ~0.06s warm marimba tick
    def sample(t, dur):
        env = math.exp(-t * 68.0)
        freq = 780.0 - 90.0 * (t / dur)
        tone = math.sin(2.0 * math.pi * freq * t) + 0.25 * math.sin(4.0 * math.pi * freq * t)
        return 0.42 * env * tone
    return synth_samples(0.065, sample)


def gen_ui_confirm():
    # ~0.12s bright two-note pop (C6 -> E6)
    def sample(t, _dur):
        if t < 0.052:
            lt = t
            env = math.exp(-lt * 45.0)
            freq = 1046.5
        else:
            lt = t - 0.052
            env = math.exp(-lt * 34.0)
            freq = 1318.5
        tone = math.sin(2.0 * math.pi * freq * lt) + 0.20 * math.sin(2.0 * math.pi * (freq * 2.0) * lt)
        return 0.45 * env * tone
    return synth_samples(0.125, sample)


def gen_ui_back():
    # ~0.10s soft downward click (G5 -> D5)
    def sample(t, _dur):
        if t < 0.045:
            lt = t
            env = math.exp(-lt * 48.0)
            freq = 784.0
        else:
            lt = t - 0.045
            env = math.exp(-lt * 38.0)
            freq = 587.33
        tone = math.sin(2.0 * math.pi * freq * lt) + 0.15 * math.sin(2.0 * math.pi * (freq * 2.0) * lt)
        return 0.40 * env * tone
    return synth_samples(0.105, sample)


def gen_run_start():
    # ~0.32s upbeat ascending 3-note chime (C5 -> E5 -> G5 -> C6)
    notes = [
        (0.00, 0.09, 523.25),
        (0.075, 0.09, 659.25),
        (0.15, 0.17, 783.99),
        (0.21, 0.14, 1046.50),
    ]

    def sample(t, _dur):
        acc = 0.0
        for start, length, freq in notes:
            if start <= t <= start + length:
                lt = t - start
                env = min(1.0, lt / 0.008) * math.exp(-lt * 16.0)
                acc += env * (math.sin(2.0 * math.pi * freq * lt) + 0.25 * math.sin(4.0 * math.pi * freq * lt))
        return 0.34 * acc
    return synth_samples(0.32, sample)


def gen_lane_switch():
    # ~0.09s subtle quick whoosh
    rng = random.Random(20261)
    lp = 0.0
    samples = []
    total = int(round(0.09 * SAMPLE_RATE))
    for i in range(total):
        t = float(i) / float(SAMPLE_RATE)
        u = t / 0.09
        env = math.sin(math.pi * u) ** 1.4
        noise = rng.uniform(-1.0, 1.0)
        lp = 0.72 * lp + 0.28 * noise
        sweep = math.sin(2.0 * math.pi * (320.0 + 380.0 * u) * t)
        samples.append((0.22 * lp + 0.20 * sweep) * env)
    return samples


def gen_duck_slide():
    # ~0.16s low cartoon slide swoosh
    rng = random.Random(20262)
    lp = 0.0
    samples = []
    total = int(round(0.16 * SAMPLE_RATE))
    for i in range(total):
        t = float(i) / float(SAMPLE_RATE)
        u = t / 0.16
        env = math.sin(math.pi * u) ** 1.2 * math.exp(-u * 1.4)
        noise = rng.uniform(-1.0, 1.0)
        lp = 0.85 * lp + 0.15 * noise
        freq = 360.0 - 210.0 * u
        tone = math.sin(2.0 * math.pi * freq * t)
        samples.append((0.28 * lp + 0.32 * tone) * env)
    return samples


def gen_super_jump():
    # ~0.24s sparkling ascending spring
    phase = 0.0
    phase2 = 0.0
    samples = []
    total = int(round(0.24 * SAMPLE_RATE))
    for i in range(total):
        t = float(i) / float(SAMPLE_RATE)
        u = t / 0.24
        freq = 360.0 + 980.0 * (u ** 0.85) + 35.0 * math.sin(2.0 * math.pi * 24.0 * t)
        phase += 2.0 * math.pi * freq / SAMPLE_RATE
        phase2 += 2.0 * math.pi * (freq * 1.5) / SAMPLE_RATE
        env = math.exp(-t * 9.5) * min(1.0, t / 0.006)
        samples.append(0.42 * env * (math.sin(phase) + 0.35 * math.sin(phase2)))
    return samples


def gen_trampoline():
    # ~0.30s bouncy cartoon boing
    phase = 0.0
    samples = []
    total = int(round(0.30 * SAMPLE_RATE))
    for i in range(total):
        t = float(i) / float(SAMPLE_RATE)
        u = t / 0.30
        base = 220.0 + 460.0 * (1.0 - math.exp(-u * 5.0))
        wobble = 65.0 * math.sin(2.0 * math.pi * 16.0 * t) * math.exp(-u * 2.5)
        freq = base + wobble
        phase += 2.0 * math.pi * freq / SAMPLE_RATE
        env = math.exp(-t * 7.5) * min(1.0, t / 0.005)
        samples.append(0.52 * env * (math.sin(phase) + 0.22 * math.sin(2.0 * phase)))
    return samples


def gen_shield_break():
    # ~0.34s crystalline shield pop + soft puff
    rng = random.Random(20263)
    lp = 0.0
    samples = []
    total = int(round(0.34 * SAMPLE_RATE))
    for i in range(total):
        t = float(i) / float(SAMPLE_RATE)
        shimmer = (
            math.sin(2.0 * math.pi * (1480.0 - 420.0 * t) * t)
            + 0.7 * math.sin(2.0 * math.pi * (2220.0 - 650.0 * t) * t)
        ) * math.exp(-t * 14.0)
        noise = rng.uniform(-1.0, 1.0)
        lp = 0.78 * lp + 0.22 * noise
        puff = lp * math.exp(-t * 9.0) * min(1.0, t / 0.02)
        thump = math.sin(2.0 * math.pi * (190.0 * math.exp(-t * 8.0)) * t) * math.exp(-t * 18.0)
        samples.append(0.32 * shimmer + 0.35 * puff + 0.35 * thump)
    return samples


def gen_obstacle_destroy():
    # ~0.24s punchy cartoon smash / crate pop
    rng = random.Random(20264)
    lp = 0.0
    samples = []
    total = int(round(0.24 * SAMPLE_RATE))
    for i in range(total):
        t = float(i) / float(SAMPLE_RATE)
        noise = rng.uniform(-1.0, 1.0)
        lp = 0.65 * lp + 0.35 * noise
        crack = lp * math.exp(-t * 18.0)
        freq = 260.0 * math.exp(-t * 14.0) + 75.0
        punch = math.sin(2.0 * math.pi * freq * t) * math.exp(-t * 20.0)
        pop = math.sin(2.0 * math.pi * 640.0 * t) * math.exp(-t * 36.0)
        samples.append(0.45 * crack + 0.50 * punch + 0.22 * pop)
    return samples


def gen_dog_bark():
    # ~0.28s playful cartoon double-yip/bark
    pulses = [
        (0.00, 0.105, 560.0, 340.0),
        (0.135, 0.130, 620.0, 370.0),
    ]
    samples = []
    total = int(round(0.28 * SAMPLE_RATE))
    for i in range(total):
        t = float(i) / float(SAMPLE_RATE)
        acc = 0.0
        for start, dur, f_hi, f_lo in pulses:
            if start <= t <= start + dur:
                lt = t - start
                u = lt / dur
                env = math.sin(math.pi * u) ** 0.85 * math.exp(-u * 1.8)
                # Arch pitch up then down like a cheerful puppy bark
                freq = f_lo + (f_hi - f_lo) * math.sin(math.pi * (u ** 0.7))
                harm = (
                    math.sin(2.0 * math.pi * freq * lt)
                    + 0.45 * math.sin(4.0 * math.pi * freq * lt)
                    + 0.18 * math.sin(6.0 * math.pi * freq * lt)
                )
                acc += 0.42 * env * harm
        samples.append(acc)
    return samples


def gen_achievement():
    # ~0.42s celebratory 3-note arpeggio chime (G5 -> B5 -> D6 -> G6)
    notes = [
        (0.00, 0.13, 783.99),
        (0.085, 0.14, 987.77),
        (0.17, 0.16, 1174.66),
        (0.255, 0.165, 1567.98),
    ]

    def sample(t, _dur):
        acc = 0.0
        for start, length, freq in notes:
            if start <= t <= start + length:
                lt = t - start
                env = min(1.0, lt / 0.007) * math.exp(-lt * 11.0)
                acc += env * (
                    math.sin(2.0 * math.pi * freq * lt)
                    + 0.30 * math.sin(4.0 * math.pi * freq * lt)
                )
        return 0.34 * acc
    return synth_samples(0.42, sample)


GENERATORS = [
    ("sfx_ui_navigate.wav", gen_ui_navigate),
    ("sfx_ui_confirm.wav", gen_ui_confirm),
    ("sfx_ui_back.wav", gen_ui_back),
    ("sfx_run_start.wav", gen_run_start),
    ("sfx_lane_switch.wav", gen_lane_switch),
    ("sfx_duck_slide.wav", gen_duck_slide),
    ("sfx_super_jump.wav", gen_super_jump),
    ("sfx_trampoline.wav", gen_trampoline),
    ("sfx_shield_break.wav", gen_shield_break),
    ("sfx_obstacle_destroy.wav", gen_obstacle_destroy),
    ("sfx_dog_bark.wav", gen_dog_bark),
    ("sfx_achievement.wav", gen_achievement),
]


def main():
    for filename, fn in GENERATORS:
        path = write_wav_mono(filename, fn())
        print(f"Generated {path}")


if __name__ == "__main__":
    main()

