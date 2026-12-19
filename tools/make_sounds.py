"""Synthesises Theia's sounds into assets/sounds. Standard library only:

    python tools/make_sounds.py

Every sound is our own: wooden knocks made of a few quickly damped resonances and a breath of
noise, and soft bell notes. The noise is seeded, so the files come out the same every time.
"""

import math
import random
import struct
import wave
from pathlib import Path

SAMPLE_RATE = 48_000
PEAK = 0.6
OUTPUT = Path(__file__).resolve().parent.parent / "assets" / "sounds"

# A wooden piece on a wooden board: (frequency in Hz, loudness, decay time in seconds).
WOOD = [(310, 1.0, 0.030), (740, 0.6, 0.018), (1630, 0.35, 0.010), (2900, 0.15, 0.005)]


def silence(seconds):
    return [0.0] * round(seconds * SAMPLE_RATE)


def knock(samples, start, loudness=1.0, pitch=1.0):
    """Adds a wooden knock at `start` seconds."""
    noise = random.Random(1)
    first = round(start * SAMPLE_RATE)
    for i in range(first, len(samples)):
        t = (i - first) / SAMPLE_RATE
        attack = min(t / 0.0008, 1.0)
        tone = sum(
            level * math.exp(-t / decay) * math.sin(2 * math.pi * pitch * frequency * t)
            for frequency, level, decay in WOOD
        )
        breath = 0.35 * math.exp(-t / 0.002) * noise.uniform(-1, 1)
        samples[i] += loudness * attack * (tone + breath)


def bell(samples, start, frequency, loudness=1.0, decay=0.25):
    """Adds a soft bell note at `start` seconds."""
    first = round(start * SAMPLE_RATE)
    for i in range(first, len(samples)):
        t = (i - first) / SAMPLE_RATE
        attack = min(t / 0.004, 1.0)
        tone = math.sin(2 * math.pi * frequency * t) * math.exp(-t / decay)
        overtone = 0.3 * math.sin(2 * math.pi * 2 * frequency * t) * math.exp(-t / (0.5 * decay))
        samples[i] += loudness * attack * (tone + overtone)


def save(name, samples):
    """Writes 16-bit mono, scaled to PEAK, with a short fade so the end never clicks."""
    fade = round(0.01 * SAMPLE_RATE)
    for i in range(fade):
        samples[-1 - i] *= i / fade
    scale = PEAK * 32767 / max(abs(sample) for sample in samples)
    frames = b"".join(struct.pack("<h", round(scale * sample)) for sample in samples)
    with wave.open(str(OUTPUT / f"{name}.wav"), "wb") as file:
        file.setnchannels(1)
        file.setsampwidth(2)
        file.setframerate(SAMPLE_RATE)
        file.writeframes(frames)


def main():
    OUTPUT.mkdir(parents=True, exist_ok=True)

    move = silence(0.18)
    knock(move, 0.0)
    save("move", move)

    # The taken piece is struck, then the capturing one lands.
    capture = silence(0.24)
    knock(capture, 0.0, loudness=0.8, pitch=1.35)
    knock(capture, 0.055)
    save("capture", capture)

    check = silence(0.45)
    knock(check, 0.0)
    bell(check, 0.03, 880.0, loudness=0.45, decay=0.12)
    save("check", check)

    end = silence(1.2)
    knock(end, 0.0)
    for start, frequency in [(0.05, 523.25), (0.17, 659.25), (0.29, 783.99)]:
        bell(end, start, frequency, loudness=0.4, decay=0.3)
    save("end", end)


if __name__ == "__main__":
    main()
