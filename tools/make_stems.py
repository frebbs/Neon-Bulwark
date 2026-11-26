#!/usr/bin/env python3
"""
tools/make_stems.py: make the CALM layer of a music loop for the adaptive
music (M10), by splitting the loop into stems.

Run with the separate Demucs environment (CPU torch; ComfyUI's is left alone):
    ~/ai/demucs-venv/bin/python -I tools/make_stems.py assets/music/dark_128.ogg assets/music/dark_128_calm.ogg

Why stems: the game fades between a calm and an intense layer of the SAME
track. Two separate ACE-Step generations would be two different tunes, so
instead the shipped loop itself (= the intense layer) is split by Demucs
(htdemucs: drums / bass / other / vocals) and the calm layer is the same
recording WITHOUT the drums and with the bass at half: the same tune, in
perfect sync, sample for sample.

The loop is laid end to end three times before separating and only the
middle copy is kept, so the separator hears across the loop seam and the
calm layer loops as seamlessly as the original. Writes Ogg Vorbis (q5-ish).
Optional --stems DIR also writes each stem as a WAV for listening.
"""
import argparse
import os
import numpy as np
import soundfile as sf
import torch
import torchaudio.functional as taf
from demucs.pretrained import get_model
from demucs.apply import apply_model

BASS_IN_CALM = 0.5


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("src")
    ap.add_argument("dst")
    ap.add_argument("--stems", default=None)
    a = ap.parse_args()

    audio, rate = sf.read(a.src, dtype="float32", always_2d=True)   # (frames, channels)
    n = audio.shape[0]
    tiled = np.concatenate([audio, audio, audio], axis=0)
    model = get_model("htdemucs")
    model.eval()
    # The game's loops are 48 kHz, the model works at 44.1 kHz: resample the
    # tiled audio down for it, and the stems back up afterwards.
    x = torch.from_numpy(tiled.T.copy())[None]          # (1, channels, frames)
    if rate != model.samplerate:
        x = taf.resample(x, rate, model.samplerate)
    ref = x.mean(0)
    mean, std = ref.mean(), ref.std()
    with torch.no_grad():
        out = apply_model(model, (x - mean) / std, device="cpu", shifts=1, split=True, overlap=0.25)[0]
    out = out * std + mean                                # (sources, channels, frames)
    if rate != model.samplerate:
        out = taf.resample(out, model.samplerate, rate)
    # Exactly 3n frames again (resampling can be a frame off), then the middle copy.
    if out.shape[-1] < 3 * n:
        out = torch.nn.functional.pad(out, (0, 3 * n - out.shape[-1]))
    stems = {name: out[i, :, n:2 * n].numpy().T for i, name in enumerate(model.sources)}

    total = sum(stems.values())
    err = float(np.sqrt(np.mean((total - audio) ** 2)) / max(np.sqrt(np.mean(audio ** 2)), 1e-9))
    calm = stems["other"] + stems["vocals"] + BASS_IN_CALM * stems["bass"]
    peak = float(np.abs(calm).max())
    if peak > 0.97:
        calm *= 0.97 / peak
    sf.write(a.dst, calm, rate, format="OGG", subtype="VORBIS")
    if a.stems:
        os.makedirs(a.stems, exist_ok=True)
        for name, s in stems.items():
            sf.write(os.path.join(a.stems, f"{name}.wav"), s, rate)

    def rms_db(s):
        return 20 * np.log10(max(float(np.sqrt(np.mean(s ** 2))), 1e-9))
    levels = "  ".join(f"{k} {rms_db(v):.1f}" for k, v in stems.items())
    print(f"{a.dst}: {n / rate:.1f} s, stems add up to the original within {err * 100:.1f}% RMS")
    print(f"  RMS dB: full {rms_db(audio):.1f}  calm {rms_db(calm):.1f}  |  {levels}")


if __name__ == "__main__":
    main()
