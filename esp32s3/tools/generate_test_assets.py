#!/usr/bin/env python3
"""
GuitarOS Chrome Edition - test asset generator.
Creates a complete test_data/ tree: music WAV tracks, drum loops,
sample pads, avatar sprite profiles with profile.json, and system
JSON files (setlist, fx_presets, records, config).

Usage: python3 tools/generate_test_assets.py [output_dir]
       (default output: test_data/)
"""
import math
import os
import random
import struct
import sys
import wave
import json

ROOT = sys.argv[1] if len(sys.argv) > 1 else "test_data"
SR = 32000          # samples/sec (matches the firmware's 32k mix)
AMP = 0.82          # master amplitude

# ================================================================
# helpers
# ================================================================
def clamp(v, lo=-1.0, hi=1.0):
    return max(lo, min(hi, v))

def save_wav(path, samples, sr=SR):
    """16-bit PCM mono WAV."""
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with wave.open(path, "w") as wf:
        wf.setnchannels(1)
        wf.setsampwidth(2)
        wf.setframerate(sr)
        frames = b"".join(
            struct.pack("<h", int(clamp(s) * 32767 * AMP)) for s in samples
        )
        wf.writeframes(frames)
    dur = len(samples) / sr
    print(f"  {path}  {dur:.1f}s  {len(samples)} samples")

def midi_to_hz(n):
    return 440.0 * 2 ** ((n - 69) / 12)

def saw(phase):
    return 2.0 * (phase - math.floor(phase)) - 1.0

def square(phase):
    return 1.0 if (phase - math.floor(phase)) < 0.5 else -1.0

def triangle(phase):
    p = phase - math.floor(phase)
    return 4.0 * abs(p - 0.5) - 1.0

class Lcg:
    def __init__(self, seed=12345):
        self.state = seed
    def noise(self):
        self.state = (self.state * 1103515245 + 12345) & 0x7FFFFFFF
        return (self.state / 0x3FFFFFFF) - 1.0

RNG = Lcg()

def kick(t):
    """sine sweep 120->40 Hz, exp decay"""
    f = 40 + 100 * math.exp(-t * 25)
    phase = f * t
    return math.sin(2 * math.pi * phase) * math.exp(-t * 12)

def snare(t, tone=185):
    n = RNG.noise()
    body = math.sin(2 * math.pi * tone * t)
    return (n * 0.6 + body * 0.4) * math.exp(-t * 22)

def hihat(t, open_=False):
    n = RNG.noise()
    return n * math.exp(-t * (30 if open_ else 90)) * 0.4

def ride(t):
    return RNG.noise() * math.exp(-t * 50) * 0.25

# ================================================================
# 1) MUSIC
# ================================================================
def gen_music():
    d = os.path.join(ROOT, "music")

    # ---- 01 Baritone Djent 130 BPM, 16 s, Drop A (A1=55Hz) ----
    sr = SR
    bpm = 130
    beat = 60.0 / bpm
    total = 16.0
    n = int(total * sr)
    out = [0.0] * n
    # bass line A1 pattern
    bass_notes = [33, 33, 45, 33, 33, 40, 33, 28]  # midi: A1,A1,A2,A1,A1,E2,A1,E1
    # guitar riff: low palm-mute chugs + accents
    riff = [33, 33, 33, 45, 33, 33, 40, 33, 33, 33, 45, 33, 36, 36, 40, 43]
    sixteenth = beat / 4
    for i in range(n):
        t = i / SR
        s = 0.0
        # kick on 1&3 (beats 0,2,4,6 of the bar)
        bt = t % (beat * 4)
        kickT = bt % beat
        if kickT < 0.18:
            s += kick(kickT) * 0.75
        # bass: saw at note freq, note changes every half-beat
        idx = int(t / (beat / 2)) % len(bass_notes)
        f = midi_to_hz(bass_notes[idx])
        ph = f * t
        s += (0.55 * saw(ph) + 0.2 * math.sin(2 * math.pi * f * t)) * 0.4
        # guitar: palm-mute chug on 16ths, accent on 1&3
        gi = int(t / sixteenth) % len(riff)
        gf = midi_to_hz(riff[gi])
        gphase = gf * t
        chug = 0.6 * saw(gphase * 2) + 0.15 * square(gphase)
        env = math.exp(-(t % sixteenth) * 40)
        s += chug * env * 0.5
        # accent crash every 2 bars
        if (t % (beat * 4)) < 0.01:
            s += RNG.noise() * math.exp(-(t % (beat * 4)) * 8) * 0.3
        out[i] = clamp(s)
    save_wav(os.path.join(d, "01_Baritone_Djent_130BPM.wav"), out)

    # ---- 02 Cyber Chrome Synth 115 BPM, 18 s ----
    bpm = 115
    beat = 60.0 / bpm
    total = 18.0
    n = int(total * sr)
    out = [0.0] * n
    arp = [45, 52, 57, 64, 57, 52, 48, 55]  # A minor pentatonic-ish
    arp_step = beat / 4
    for i in range(n):
        t = i / SR
        s = 0.0
        # arpeggiated synth (triangle waves, detuned pair)
        ai = int(t / arp_step) % len(arp)
        f1 = midi_to_hz(arp[ai])
        f2 = f1 * 1.005  # detune
        ph1 = f1 * t
        ph2 = f2 * t
        env = math.exp(-(t % arp_step) * 6)
        s += (0.4 * triangle(ph1) + 0.35 * triangle(ph2)) * env * 0.55
        # pad: slow sine chords
        chord_t = t % (beat * 4)
        pad_env = min(1.0, chord_t * 2)
        s += (math.sin(2 * math.pi * midi_to_hz(45) * t) * 0.18 +
              math.sin(2 * math.pi * midi_to_hz(52) * t) * 0.14 +
              math.sin(2 * math.pi * midi_to_hz(59) * t) * 0.10) * pad_env
        # hat on 8ths
        ht = t % (beat / 2)
        s += hihat(ht) * 0.3
        # kick on 1&3
        kt = t % beat
        if (int(t / beat) % 2) == 0 and kt < 0.15:
            s += kick(kt) * 0.6
        out[i] = clamp(s)
    save_wav(os.path.join(d, "02_Cyber_Chrome_Synth_115BPM.wav"), out)

    # ---- 03 Metal Breakdown 140 BPM, 15 s ----
    bpm = 140
    beat = 60.0 / bpm
    total = 15.0
    n = int(total * sr)
    out = [0.0] * n
    for i in range(n):
        t = i / SR
        s = 0.0
        # double-kick 16ths
        dt16 = t % (beat / 2)
        s += kick(dt16) * 0.7
        # heavy chug with half-step slides
        half_step = beat / 2
        hi = int(t / half_step) % 8
        freqs = [41.2, 41.2, 38.9, 41.2, 43.7, 41.2, 36.7, 38.9]  # E1 phrygian-ish
        f = freqs[hi]
        env = math.exp(-(t % half_step) * 30)
        s += (0.7 * saw(f * t * 2) + 0.2 * square(f * t)) * env * 0.55
        # snare accent on beats 2&4 of 4-beat phrase
        b4 = t % (beat * 4)
        beat_pos = int(b4 / beat)
        st = b4 - beat_pos * beat
        if beat_pos in (1, 3) and st < 0.12:
            s += snare(st) * 0.8
        # crash on phrase boundary
        if b4 < 0.01:
            s += RNG.noise() * math.exp(-b4 * 6) * 0.4
        out[i] = clamp(s)
    save_wav(os.path.join(d, "03_Metal_Breakdown_140BPM.wav"), out)

# ================================================================
# 2) DRUM LOOPS (1 bar each, loopable)
# ================================================================
def gen_drums():
    d = os.path.join(ROOT, "drums")

    def drum_loop(name, bpm, beats=4, pattern=None, total_beats=8):
        beat = 60.0 / bpm
        n = int(beat * total_beats * SR)
        out = [0.0] * n
        if pattern is None:
            pattern = ["K", "-", "H", "-", "S", "-", "H", "-"] * (total_beats // 4)
        for i in range(n):
            t = i / SR
            sixteenth = beat / 2
            si = int(t / sixteenth) % len(pattern)
            s = 0.0
            local_t = t - si * sixteenth
            c = pattern[si]
            if c == "K":
                s += kick(local_t) * 0.8
            elif c == "S":
                s += snare(local_t) * 0.8
            elif c == "H":
                s += hihat(local_t) * 0.45
            elif c == "O":
                s += hihat(local_t, open_=True) * 0.4
            elif c == "R":
                s += ride(local_t)
            out[i] = clamp(s)
        save_wav(os.path.join(d, name), out)

    drum_loop("Rock_Beat_120BPM.wav", 120, total_beats=8,
              pattern=["K","-","H","-","S","-","H","-","K","K","H","-","S","-","H","O"])
    drum_loop("Metal_DoubleKick_145BPM.wav", 145, total_beats=8,
              pattern=["K","K","H","K","K","H","S","K","K","K","H","K","K","H","S","O"])
    drum_loop("Trap_Cyber_95BPM.wav", 95, total_beats=8,
              pattern=["K","-","-","K","-","H","S","-","K","-","-","-","K","H","S","R"])

# ================================================================
# 3) SAMPLE PADS
# ================================================================
def gen_samples():
    d = os.path.join(ROOT, "samples")

    # Sub Drop 808: 600 -> 35 Hz sweep, 1.2 s
    dur = 1.2
    n = int(dur * SR)
    out = [0.0] * n
    ph = 0.0
    for i in range(n):
        t = i / SR
        f = 35 + 565 * math.exp(-t * 6)
        ph += f / SR
        env = math.exp(-t * 2.5) * min(1, t * 200)
        out[i] = math.sin(2 * math.pi * ph) * env
    save_wav(os.path.join(d, "01_Sub_Drop_808.wav"), out)

    # Chrome Laser: sine sweep 2200 -> 180 Hz, 0.35 s
    dur = 0.35
    n = int(dur * SR)
    out = [0.0] * n
    ph = 0.0
    for i in range(n):
        t = i / SR
        f = 180 + 2020 * math.exp(-t * 18)
        ph += f / SR
        env = math.exp(-t * 10)
        out[i] = math.sin(2 * math.pi * ph) * env
    save_wav(os.path.join(d, "02_Chrome_Laser.wav"), out)

    # Air Horn Metal: stacked saws at F3/A3/C4 with vibrato, 0.8 s
    dur = 0.8
    n = int(dur * SR)
    out = [0.0] * n
    for i in range(n):
        t = i / SR
        vib = 1 + 0.008 * math.sin(2 * math.pi * 6 * t)
        env = min(1.0, t * 100) * math.exp(-t * 2.2)
        s = (saw(midi_to_hz(53) * vib * t / 1) +
             saw(midi_to_hz(57) * vib * t / 1) +
             saw(midi_to_hz(60) * vib * t / 1)) / 3.0
        out[i] = s * env
    save_wav(os.path.join(d, "03_Air_Horn_Metal.wav"), out)

    # Glitch Snare: white noise bursts + bit-crushed body, 0.3 s
    dur = 0.3
    n = int(dur * SR)
    out = [0.0] * n
    for i in range(n):
        t = i / SR
        burst = 0 if t < 0.001 or 0.08 <= t < 0.085 or 0.16 <= t < 0.165 else 1
        env = math.exp(-t * 20)
        body = math.sin(2 * math.pi * 220 * t) * 0.3
        bits = int(RNG.noise() * 4) / 4.0  # quantize
        out[i] = (bits * 0.7 + body) * env * burst
    save_wav(os.path.join(d, "04_Glitch_Snare.wav"), out)

# ================================================================
# 4) AVATAR PROFILES
# ================================================================
def gen_avatars():
    base = os.path.join(ROOT, "avatars")

    profiles = {
        "chrome_kitty": {
            "name": "Chrome Kitty",
            "fps": 24,
            "states": {
                "idle":   ["idle_0.bin"],
                "smile":  ["smile_0.bin"],
                "rage":   ["rage_0.bin", "rage_1.bin"],
                "solo":   ["solo_0.bin"],
                "sleep":  ["sleep_0.bin"],
                "strobe": ["strobe_0.bin"],
            },
            "desc": "Chrome Hello Kitty with orbit ring and bow",
        },
        "cyber_skull": {
            "name": "Cyber Skull",
            "fps": 30,
            "states": {
                "idle":   ["idle_0.bin"],
                "smile":  ["smile_0.bin"],
                "rage":   ["rage_0.bin", "rage_1.bin"],
                "solo":   ["solo_0.bin"],
                "sleep":  ["sleep_0.bin"],
                "strobe": ["strobe_0.bin"],
            },
            "desc": "Mechanical skull with jaw reacting to volume",
        },
        "mecha_cat": {
            "name": "Mecha Cat",
            "fps": 24,
            "states": {
                "idle":   ["idle_0.bin"],
                "smile":  ["smile_0.bin"],
                "rage":   ["rage_0.bin"],
                "solo":   ["solo_0.bin"],
                "sleep":  ["sleep_0.bin"],
                "strobe": ["strobe_0.bin"],
            },
            "desc": "Cyber cat in a visor helmet",
        },
    }

    for prof_name, info in profiles.items():
        prof_dir = os.path.join(base, prof_name)
        os.makedirs(prof_dir, exist_ok=True)
        # profile.json
        with open(os.path.join(prof_dir, "profile.json"), "w") as f:
            json.dump(info, f, indent=2)
        # generate 64x64 RGB565 .bin sprites (solid chrome circle + state tint)
        for state, frames in info["states"].items():
            for fi, fname in enumerate(frames):
                w = h = 64
                # tint varies by state
                tints = {
                    "idle":   0x606060, "smile":  0xC0C0C0, "rage":   0xE0E0E0,
                    "solo":   0xFFFFFF, "sleep":  0x404040, "strobe": 0x1A1A1A,
                }
                tint = tints.get(state, 0xC0C0C0)
                r = ((tint >> 8) & 0xF8) | 7
                gg = ((tint >> 3) & 0xFC) | 3
                b = ((tint << 3) & 0xF8) | 7
                buf = bytearray(w * h * 2)
                idx = 0
                for y in range(h):
                    for x in range(w):
                        dx, dy = x - 32, y - 32
                        if dx * dx + dy * dy <= 900:
                            buf[idx] = r | (gg >> 5)
                            buf[idx + 1] = ((gg << 3) & 0xE0) | (b >> 3)
                        else:
                            buf[idx] = 0
                            buf[idx + 1] = 0
                        idx += 2
                with open(os.path.join(prof_dir, fname), "wb") as f:
                    f.write(bytes(buf))

    print(f"  {base}/ - 3 profiles with sprites + profile.json")

# ================================================================
# 5) SYSTEM JSON FILES
# ================================================================
def gen_system():
    d = os.path.join(ROOT, "system")
    os.makedirs(d, exist_ok=True)

    setlist = {
        "songs": [
            {"name": "MACHINE HEAD",       "tuning": 1, "bpm": 124, "ledMode": 3, "ledBright": 110, "track": "/music/01_Baritone_Djent_130BPM.wav"},
            {"name": "CITY OF BLINDING LIGHTS", "tuning": 0, "bpm": 132, "ledMode": 4, "ledBright": 90,  "track": "/music/02_Cyber_Chrome_Synth_115BPM.wav"},
            {"name": "BREAKDOWN MACHINE",  "tuning": 3, "bpm": 140, "ledMode": 5, "ledBright": 130, "track": "/music/03_Metal_Breakdown_140BPM.wav"},
            {"name": "ACOUSTIC BREAK",     "tuning": 2, "bpm": 90,  "ledMode": 6, "ledBright": 55,  "track": ""},
        ]
    }
    with open(os.path.join(d, "setlist.json"), "w") as f:
        json.dump(setlist, f, indent=2)
    print(f"  {d}/setlist.json  4 songs")

    fx_presets = {
        "presets": [
            {"name": "Clean Chrome",  "gain": 0.15, "tone": 0.70, "delayMix": 0.25, "delayTime": 350, "delayFb": 0.30, "master": 0.80},
            {"name": "Crunch",        "gain": 0.45, "tone": 0.55, "delayMix": 0.15, "delayTime": 220, "delayFb": 0.25, "master": 0.80},
            {"name": "Baritone Chug", "gain": 0.80, "tone": 0.35, "delayMix": 0.08, "delayTime": 180, "delayFb": 0.20, "master": 0.85},
            {"name": "Lead Solo",     "gain": 0.70, "tone": 0.85, "delayMix": 0.40, "delayTime": 450, "delayFb": 0.45, "master": 0.90},
        ]
    }
    with open(os.path.join(d, "fx_presets.json"), "w") as f:
        json.dump(fx_presets, f, indent=2)
    print(f"  {d}/fx_presets.json  4 presets")

    records = {
        "avatar_best": 2450,
        "runner_best": 1875,
        "runner_easy": 3200,
        "rhythm_best": 9800,
        "difficulty": 1,
    }
    with open(os.path.join(d, "records.json"), "w") as f:
        json.dump(records, f, indent=2)
    print(f"  {d}/records.json")

    config = {
        "wifi":     {"mode": 0, "staSsid": "", "staPass": "", "apSsid": "GuitarOS-Test", "apPass": "chromemetal"},
        "bt":       {"enabled": True, "role": 0, "name": "GuitarOS Test"},
        "espnow":   {"enabled": False, "chan": 1, "peer": ""},
        "screen":   {"brightness": 200, "rotation": 0, "sleepSec": 60, "language": "en",
                     "theme": "liquid_chrome", "wallpaper": "", "orientation": 0},
        "guitar":   {"gain": 1.0, "gate": 0.02, "rageThresh": 0.45, "soloHz": 350, "agc": True},
        "led":      {"count": 30, "brightness": 80, "mode": 1},
        "audio":    {"master": 0.9, "music": 0.85, "sfx": 1.0, "synth": 0.6},
        "avatar":   {"profile": "chrome_kitty", "fps": 24},
        "strobe":   {"bpm": 140, "pattern": 1},
        "battery":  {"calFull": 4200.0, "calEmpty": 3300.0, "scale": 1.0},
        "fx":       {"on": False, "bypass": False, "gain": 0.45, "tone": 0.55,
                     "time": 220, "fb": 0.25, "mix": 0.15, "master": 0.8, "preset": 1},
        "system":   {"calibrated": True},
    }
    with open(os.path.join(d, "config.json"), "w") as f:
        json.dump(config, f, indent=2)
    print(f"  {d}/config.json")

# ================================================================
# main
# ================================================================
if __name__ == "__main__":
    print(f"GuitarOS Chrome - generating test assets in {ROOT}/")
    gen_music()
    gen_drums()
    gen_samples()
    gen_avatars()
    gen_system()
    total = sum(len(files) for _, _, files in os.walk(ROOT))
    size = sum(os.path.getsize(os.path.join(r, f)) for r, _, fs in os.walk(ROOT) for f in fs)
    print(f"\nDone: {total} files, {size / 1024:.0f} KB in {ROOT}/")
