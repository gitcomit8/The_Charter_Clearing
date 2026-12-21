"""
Synthesizes cozy, clean 16-bit 44.1 kHz mono .wav placeholder audio assets
into AudioSource/ matching Section 11.1 of the Master Implementation Specification.
No external dependencies required (uses Python stdlib: math, struct, wave, os).
"""
import math
import os
import struct
import wave

SAMPLE_RATE = 44100
OUT_DIR = os.path.join(r"D:\The_Charter_Clearing", "AudioSource")
os.makedirs(OUT_DIR, exist_ok=True)


def write_wav(filename: str, samples: list[float]):
	path = os.path.join(OUT_DIR, filename)
	with wave.open(path, "w") as wf:
		wf.setnchannels(1)
		wf.setsampwidth(2)
		wf.setframerate(SAMPLE_RATE)
		clamped = [max(-0.98, min(0.98, s)) for s in samples]
		raw = b"".join(struct.pack("<h", int(s * 32767.0)) for s in clamped)
		wf.writeframes(raw)
	print(f"[AudioGen] Wrote {filename} ({len(samples)/SAMPLE_RATE:.2f}s)")


def env_exp(t: float, attack: float, decay: float) -> float:
	if t < attack:
		return t / max(attack, 1e-6)
	return math.exp(-(t - attack) * decay)


def synth_ui_click():
	dur = 0.08
	n = int(SAMPLE_RATE * dur)
	return [0.4 * env_exp(i / SAMPLE_RATE, 0.004, 42.0) * math.sin(2 * math.pi * 680 * (i / SAMPLE_RATE)) for i in range(n)]


def synth_error_buzz():
	dur = 0.18
	n = int(SAMPLE_RATE * dur)
	out = []
	for i in range(n):
		t = i / SAMPLE_RATE
		sig = 0.6 * math.sin(2 * math.pi * 175 * t) + 0.4 * math.sin(2 * math.pi * 233 * t)
		out.append(0.38 * env_exp(t, 0.008, 9.0) * sig)
	return out


def synth_build_place():
	dur = 0.25
	n = int(SAMPLE_RATE * dur)
	out = []
	for i in range(n):
		t = i / SAMPLE_RATE
		freq = 160.0 - 70.0 * (t / dur)
		sig = math.sin(2 * math.pi * freq * t) + 0.3 * math.sin(2 * math.pi * 320 * t)
		out.append(0.55 * env_exp(t, 0.005, 16.0) * sig)
	return out


def synth_build_complete():
	dur = 0.40
	n = int(SAMPLE_RATE * dur)
	notes = [523.25, 659.25, 783.99]
	out = []
	for i in range(n):
		t = i / SAMPLE_RATE
		s = 0.0
		for idx, f in enumerate(notes):
			dt = t - idx * 0.06
			if dt >= 0:
				s += 0.32 * env_exp(dt, 0.005, 8.0) * math.sin(2 * math.pi * f * dt)
		out.append(s)
	return out


def synth_harvest_pop():
	dur = 0.15
	n = int(SAMPLE_RATE * dur)
	out = []
	for i in range(n):
		t = i / SAMPLE_RATE
		freq = 440.0 + 380.0 * (t / dur)
		out.append(0.30 * env_exp(t, 0.006, 22.0) * math.sin(2 * math.pi * freq * t))
	return out


def synth_coin_chime():
	dur = 0.30
	n = int(SAMPLE_RATE * dur)
	out = []
	for i in range(n):
		t = i / SAMPLE_RATE
		s = 0.35 * env_exp(t, 0.004, 11.0) * math.sin(2 * math.pi * 987.77 * t)
		if t > 0.07:
			dt = t - 0.07
			s += 0.35 * env_exp(dt, 0.004, 9.0) * math.sin(2 * math.pi * 1318.51 * dt)
		out.append(s)
	return out


def synth_season_bell():
	dur = 1.20
	n = int(SAMPLE_RATE * dur)
	out = []
	for i in range(n):
		t = i / SAMPLE_RATE
		s = (
			0.45 * env_exp(t, 0.01, 2.8) * math.sin(2 * math.pi * 523.25 * t)
			+ 0.25 * env_exp(t, 0.01, 3.6) * math.sin(2 * math.pi * 1046.50 * t)
			+ 0.15 * env_exp(t, 0.01, 4.8) * math.sin(2 * math.pi * 1567.98 * t)
		)
		out.append(s)
	return out


def synth_charter_bloom():
	dur = 2.50
	n = int(SAMPLE_RATE * dur)
	chord = [261.63, 329.63, 392.00, 523.25, 659.25]
	out = []
	for i in range(n):
		t = i / SAMPLE_RATE
		s = 0.0
		for idx, f in enumerate(chord):
			dt = t - idx * 0.12
			if dt >= 0:
				s += 0.20 * env_exp(dt, 0.04, 1.3) * math.sin(2 * math.pi * f * dt)
		out.append(s)
	return out


def synth_village_loop():
	# Gentle 8-second cozy pentatonic acoustic loop
	dur = 8.0
	n = int(SAMPLE_RATE * dur)
	melody = [
		(0.0, 261.63), (0.5, 329.63), (1.0, 392.00), (1.5, 329.63),
		(2.0, 293.66), (2.5, 349.23), (3.0, 440.00), (3.5, 349.23),
		(4.0, 261.63), (4.5, 392.00), (5.0, 523.25), (5.5, 392.00),
		(6.0, 293.66), (6.5, 329.63), (7.0, 392.00), (7.5, 329.63),
	]
	out = [0.0] * n
	for start, freq in melody:
		start_i = int(start * SAMPLE_RATE)
		note_len = int(0.85 * SAMPLE_RATE)
		for k in range(note_len):
			idx = (start_i + k) % n
			t = k / SAMPLE_RATE
			pad = 0.12 * env_exp(t, 0.03, 3.2) * (math.sin(2 * math.pi * freq * t) + 0.2 * math.sin(2 * math.pi * freq * 2 * t))
			out[idx] += pad
	return out


def synth_clearing_loop():
	# Soft warm breeze + sparse distant bird-like chirps (4s loop)
	dur = 4.0
	n = int(SAMPLE_RATE * dur)
	out = []
	for i in range(n):
		t = i / SAMPLE_RATE
		breeze = 0.04 * (math.sin(2 * math.pi * 0.25 * t) * 0.5 + 0.5) * math.sin(2 * math.pi * 110.0 * t + 0.8 * math.sin(2 * math.pi * 0.5 * t))
		chirp = 0.0
		if 1.1 <= t <= 1.24:
			dt = t - 1.1
			chirp = 0.06 * env_exp(dt, 0.01, 20.0) * math.sin(2 * math.pi * (1700 + 600 * dt / 0.14) * dt)
		elif 2.8 <= t <= 2.95:
			dt = t - 2.8
			chirp = 0.05 * env_exp(dt, 0.01, 18.0) * math.sin(2 * math.pi * (1900 - 400 * dt / 0.15) * dt)
		out.append(breeze + chirp)
	return out


def main():
	write_wav("SFX_UI_Click.wav", synth_ui_click())
	write_wav("SFX_Error_Buzz.wav", synth_error_buzz())
	write_wav("SFX_Build_Place.wav", synth_build_place())
	write_wav("SFX_Build_Complete.wav", synth_build_complete())
	write_wav("SFX_Harvest_Pop.wav", synth_harvest_pop())
	write_wav("SFX_Coin_Chime.wav", synth_coin_chime())
	write_wav("SFX_Season_Bell.wav", synth_season_bell())
	write_wav("SFX_Charter_Bloom.wav", synth_charter_bloom())
	write_wav("MUS_VillageLoop.wav", synth_village_loop())
	write_wav("AMB_ClearingLoop.wav", synth_clearing_loop())
	print("[AudioGen] All 10 audio assets generated successfully.")


if __name__ == "__main__":
	main()
