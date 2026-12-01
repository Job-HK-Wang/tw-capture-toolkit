# SPDX-License-Identifier: GPL-3.0-or-later
"""Synthesize the CC0 shutter audio and encode it with FFmpeg's libmp3lame."""

import argparse
import io
import math
from pathlib import Path
import random
import struct
import subprocess
import wave


SAMPLE_RATE = 44_100
DURATION = 0.25


def render_wav():
    """Return mono PCM with three damped mechanical clicks."""
    # Trigger, shutter closure, and a quieter spring return.
    clicks = (
        (0.014, 1.00, 0.011, 1240.0),
        (0.096, 0.68, 0.014, 1020.0),
        (0.129, 0.22, 0.016, 1680.0),
    )
    noise = random.Random(47023)
    smooth_noise = 0.0
    samples = []
    for index in range(round(DURATION * SAMPLE_RATE)):
        time = index / SAMPLE_RATE
        transient = noise.uniform(-1.0, 1.0)
        smooth_noise += 0.24 * (transient - smooth_noise)
        texture = transient * 0.32 + smooth_noise * 0.68
        sample = 0.0
        for onset, level, decay, frequency in clicks:
            elapsed = time - onset
            if 0.0 <= elapsed < decay * 5:
                envelope = min(elapsed / 0.0015, 1.0) * math.exp(-elapsed / decay)
                resonance = math.sin(math.tau * frequency * elapsed)
                body = math.sin(math.tau * 460.0 * elapsed)
                sample += level * envelope * (0.64 * texture + 0.23 * resonance + 0.13 * body)
        samples.append(sample)

    scale = 0.65 * 32767 / max(map(abs, samples))
    pcm = struct.pack(f"<{len(samples)}h", *(round(sample * scale) for sample in samples))
    output = io.BytesIO()
    with wave.open(output, "wb") as wav:
        wav.setparams((1, 2, SAMPLE_RATE, 0, "NONE", "not compressed"))
        wav.writeframes(pcm)
    return output.getvalue()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--ffmpeg", default="ffmpeg", help="FFmpeg executable with libmp3lame")
    parser.add_argument("--output", type=Path, default=Path(__file__).with_name("camera_shutter.mp3"))
    args = parser.parse_args()

    encoded = subprocess.run(
        [
            args.ffmpeg, "-hide_banner", "-loglevel", "error", "-i", "pipe:0",
            "-c:a", "libmp3lame", "-b:a", "96k", "-map_metadata", "-1",
            "-write_xing", "0", "-id3v2_version", "0", "-f", "mp3", "pipe:1",
        ],
        input=render_wav(),
        stdout=subprocess.PIPE,
        check=True,
    )
    args.output.write_bytes(encoded.stdout)


if __name__ == "__main__":
    main()
