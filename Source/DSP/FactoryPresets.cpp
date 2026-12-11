#include "FactoryPresets.h"

namespace {
// ホストのプログラム一覧の並び。番号は保存されるので並べ替えない（先頭 12 個は v2 と同じ、後ろに足すだけ。フォルダは "category" で分ける）。
// v2 からのものは "params"（つまみの値）、V3 からのものは "preset"（PresetFormat の JSON、AI の出力と同じ形）で持つ
// MSVC は 1 つの文字列リテラルを約 16 KB までしか持てないので、プリセットの区切りで分けて実行時につなぐ
const char* const FACTORY_PRESETS_JSON[] = {
R"JSON([
  {"name": "Initial Program", "category": "", "params": {}},
  {"name": "Voice Lead", "category": "Lead", "params": {"OSC_WAVE_TYPE": "NES_Square12.5%", "AMPENV_DECAY": 5.0, "AMPENV_SUSTAIN": 0.0,
                                    "VIBRATO_ENABLE": true, "VIBRATO_DEPTH": 0.05, "VIBRATO_SPEED": 13.0}},
  {"name": "String", "category": "Synth & Pad", "params": {"AMPENV_ATTACK": 1.0, "VIBRATO_ENABLE": true, "VIBRATO_DEPTH": 0.05, "VIBRATO_SPEED": 5.0}},
  {"name": "Mallet", "category": "Keys & Bells", "params": {"AMPENV_DECAY": 0.5, "AMPENV_SUSTAIN": 0.0}},
  {"name": "Brass", "category": "Backing", "params": {"OSC_WAVE_TYPE": "NES_Square25%", "AMPENV_DECAY": 0.05, "AMPENV_SUSTAIN": 0.6,
                               "VIBRATO_ENABLE": true, "VIBRATO_DEPTH": 0.05, "VIBRATO_SPEED": 6.0}},
  {"name": "Modulated Lead", "category": "Lead", "params": {"VIBRATO_ENABLE": true, "VIBRATO_DEPTH": 1.0, "VIBRATO_SPEED": 6.0,
                                        "VIBRATO_ATTACKTIME": 3.0}},
  {"name": "Backing Lead", "category": "Backing", "params": {"AMPENV_DECAY": 0.3, "AMPENV_SUSTAIN": 0.5}},
  {"name": "Riser Lead", "category": "Lead", "params": {"SWEEP_SWITCH": "Positive", "SWEEP_TIME": 3.0}},
  {"name": "Noise Hihat", "category": "Drums", "params": {"OSC_WAVE_TYPE": "NES_LongNoise", "AMPENV_DECAY": 0.2, "AMPENV_SUSTAIN": 0.0}},
  {"name": "Noise Snare", "category": "Drums", "params": {"OSC_WAVE_TYPE": "NES_LongNoise", "AMPENV_DECAY": 0.8, "AMPENV_SUSTAIN": 0.0}},
  {"name": "Noise Cymbal", "category": "Drums", "params": {"OSC_WAVE_TYPE": "NES_LongNoise", "AMPENV_ATTACK": 0.1, "AMPENV_DECAY": 2.5,
                                      "AMPENV_SUSTAIN": 0.0}},
  {"name": "Pulse Bass&Tom", "category": "Bass", "params": {"AMPENV_DECAY": 0.2, "AMPENV_SUSTAIN": 0.0, "SWEEP_SWITCH": "Negative",
                                        "SWEEP_TIME": 0.4}},
  {"name": "Twin Lead", "category": "Lead", "preset": {"name": "Twin Lead", "explanation": "Two detuned pulses spread left and right, light chorus and echo",
    "oscillators": [
      {"layer": 1, "palette": ["Square25"], "knobs": {"vibratoOn": true, "vibratoDelay": true, "vibratoDepth": 0.3, "vibratoSpeed": 5, "vibratoAttack": 4},
       "rows": [{"row": "volume", "shape": "adsr", "length": 16, "strength": 1}]},
      {"layer": 2, "palette": ["Square12.5"], "knobs": {"vibratoOn": true, "vibratoDelay": true, "vibratoDepth": 0.3, "vibratoSpeed": 5, "vibratoAttack": 4},
       "rows": [{"row": "volume", "shape": "adsr", "length": 16, "strength": 1}]}],
    "effects": {"chorus": {"mix": 25}, "echo": {"on": true, "time": 0.25, "repeat": 2, "volume": 40, "pingPong": true}},
    "layers": {"L1": {"pan": -30, "detuneCent": -6}, "L2": {"enable": true, "level": 70, "pan": 30, "detuneCent": 6}}}},
  {"name": "Chord Arp", "category": "Backing", "preset": {"name": "Chord Arp", "explanation": "Fast major arpeggio loop on one key, NES circuit",
    "oscillators": [
      {"layer": 1, "palette": ["Square50"],
       "rows": [{"row": "volume", "shape": "decay", "length": 24, "strength": 1},
                {"row": "arpeggio", "steps": [0, 4, 7, 12], "loop": [0, 3], "stepMs": 50}]}],
    "effects": {"circuit": {"model": "NES"}, "reverb": {"mix": 15}}}},
  {"name": "GB Bass", "category": "Bass", "preset": {"name": "GB Bass", "explanation": "Punchy pulse bass with a sub triangle an octave down, Game Boy circuit",
    "oscillators": [
      {"layer": 1, "palette": ["Square25"], "rows": [{"row": "volume", "shape": "decay", "length": 12, "strength": 1}]},
      {"layer": 2, "palette": ["Triangle"], "rows": [{"row": "volume", "steps": [15]}]}],
    "effects": {"circuit": {"model": "GameBoy"}},
    "layers": {"L2": {"enable": true, "level": 80, "detuneSemi": -12}}}},
  {"name": "C64 Pad", "category": "Synth & Pad", "preset": {"name": "C64 Pad", "explanation": "Slow saw swell through a low-pass sweep, wide chorus and reverb",
    "oscillators": [
      {"layer": 1, "palette": ["Saw"], "knobs": {"releaseTime": 600, "filterType": "LowPass", "resonance": 30, "cutoffKeytrack": 50},
       "rows": [{"row": "volume", "shape": "swell", "length": 24, "strength": 1, "stepMs": 40},
                {"row": "cutoff", "shape": "swell", "length": 32, "strength": 1, "stepMs": 40}]}],
    "effects": {"circuit": {"model": "C64"}, "chorus": {"mix": 45, "depth": 50, "width": 100}, "reverb": {"size": 80, "mix": 35}}}},
  {"name": "Wah Bass", "category": "Bass", "preset": {"name": "Wah Bass", "explanation": "Saw bass with a looping resonant wah",
    "oscillators": [
      {"layer": 1, "palette": ["Saw"], "knobs": {"filterType": "LowPass", "resonance": 65, "cutoffKeytrack": 50},
       "rows": [{"row": "volume", "shape": "decay", "length": 32, "strength": 1},
                {"row": "cutoff", "shape": "wah", "strength": 0.7, "loop": [0, 7], "smooth": true}]}]}},
  {"name": "Chip Kick", "category": "Drums", "preset": {"name": "Chip Kick", "explanation": "Triangle with a fast pitch drop, short decay",
    "oscillators": [
      {"layer": 1, "palette": ["Triangle"],
       "rows": [{"row": "volume", "shape": "decay", "length": 8, "strength": 1},
                {"row": "pitch", "shape": "pitch_down", "length": 6, "strength": 1}]}]}},
  {"name": "PSG Bell", "category": "Keys & Bells", "preset": {"name": "PSG Bell", "explanation": "Thin pulse with a long decay, PSG circuit, echo and reverb",
    "oscillators": [
      {"layer": 1, "palette": ["Square12.5"], "rows": [{"row": "volume", "shape": "decay", "length": 32, "strength": 1, "stepMs": 40}]},
      {"layer": 2, "palette": ["Sine"], "rows": [{"row": "volume", "shape": "decay", "length": 16, "strength": 0.8, "stepMs": 40}]}],
    "effects": {"circuit": {"model": "PSG"}, "echo": {"on": true, "time": 0.3, "repeat": 3, "volume": 35}, "reverb": {"mix": 25}},
    "layers": {"L2": {"enable": true, "level": 40, "detuneSemi": 12}}}},
  {"name": "Layer Snare", "category": "Drums", "preset": {"name": "Layer Snare", "explanation": "Short noise burst over a dropping triangle body",
    "oscillators": [
      {"layer": 1, "palette": ["NoiseShort"], "rows": [{"row": "volume", "shape": "decay", "length": 10, "strength": 1}]},
      {"layer": 2, "palette": ["Triangle"],
       "rows": [{"row": "volume", "shape": "decay", "length": 6, "strength": 1},
                {"row": "pitch", "shape": "pitch_down", "length": 4, "strength": 0.6}]}],
    "layers": {"L2": {"enable": true, "level": 70}}}},
  {"name": "Pulse Hero", "category": "Lead", "preset": {"name": "Pulse Hero", "explanation": "Thin pulse attack into a 25% pulse, delayed vibrato, NES circuit and echo",
    "oscillators": [
      {"layer": 1, "palette": ["Square12.5", "Square25"], "knobs": {"vibratoOn": true, "vibratoDelay": true, "vibratoDepth": 0.35, "vibratoSpeed": 6, "vibratoAttack": 5},
       "rows": [{"row": "volume", "steps": [15, 14, 13, 12, 12, 11]},
                {"row": "wave", "steps": ["A", "A", "B"]}]}],
    "effects": {"circuit": {"model": "NES"}, "echo": {"on": true, "time": 0.3, "repeat": 2, "volume": 30}}}},
  {"name": "Sine Whistle", "category": "Lead", "preset": {"name": "Sine Whistle", "explanation": "Pure sine that scoops up into the note, gentle vibrato and reverb",
    "oscillators": [
      {"layer": 1, "palette": ["Sine"], "knobs": {"vibratoOn": true, "vibratoDelay": true, "vibratoDepth": 0.4, "vibratoSpeed": 6, "vibratoAttack": 6},
       "rows": [{"row": "volume", "steps": [8, 12, 15, 14, 13]},
                {"row": "pitch", "steps": [-120, -70, -35, -12, 0], "smooth": true}]}],
    "effects": {"reverb": {"size": 60, "mix": 25}}}},
  {"name": "Saw Screamer", "category": "Lead", "preset": {"name": "Saw Screamer", "explanation": "Two detuned saws through a resonant low-pass, C64 drive and chorus",
    "oscillators": [
      {"layer": 1, "palette": ["Saw"], "knobs": {"filterType": "LowPass", "resonance": 45, "cutoffKeytrack": 60, "vibratoOn": true, "vibratoDepth": 0.25, "vibratoSpeed": 5},
       "rows": [{"row": "volume", "steps": [15, 15, 14, 13, 12]},
                {"row": "cutoff", "steps": [100, 92, 84, 78, 74, 72], "smooth": true}]},
      {"layer": 2, "palette": ["Saw"], "knobs": {"filterType": "LowPass", "resonance": 45, "cutoffKeytrack": 60},
       "rows": [{"row": "volume", "steps": [15, 15, 14, 13, 12]},
                {"row": "cutoff", "steps": [100, 92, 84, 78, 74, 72], "smooth": true}]}],
    "effects": {"circuit": {"model": "C64", "drive": 45}, "chorus": {"mix": 30, "depth": 40}},
    "layers": {"L1": {"pan": -20, "detuneCent": -8}, "L2": {"enable": true, "level": 85, "pan": 20, "detuneCent": 8}}}},
  {"name": "Duty Cycle Lead", "category": "Lead", "preset": {"name": "Duty Cycle Lead", "explanation": "Pulse width cycles 50 > 25 > 12.5 > 25 in a loop for a moving tone",
    "oscillators": [
      {"layer": 1, "palette": ["Square50", "Square25", "Square12.5", "Square25"], "knobs": {"vibratoOn": true, "vibratoDelay": true, "vibratoDepth": 0.3, "vibratoSpeed": 5, "vibratoAttack": 4},
       "rows": [{"row": "volume", "shape": "adsr", "length": 16, "strength": 1},
                {"row": "wave", "steps": ["A", "B", "C", "D"], "loop": [0, 3], "stepMs": 70}]}],
    "effects": {"circuit": {"model": "NES"}, "reverb": {"mix": 15}}}},)JSON",
R"JSON(  {"name": "GB Wave Lead", "category": "Lead", "preset": {"name": "GB Wave Lead", "explanation": "Custom 32-sample wave like the Game Boy wave channel, soft vibrato",
    "oscillators": [
      {"layer": 1, "palette": [{"custom": [8, 11, 13, 15, 15, 14, 12, 10, 9, 9, 10, 12, 14, 15, 14, 11, 8, 5, 2, 1, 0, 1, 3, 5, 6, 6, 5, 3, 1, 0, 2, 5]}],
       "knobs": {"vibratoOn": true, "vibratoDelay": true, "vibratoDepth": 0.3, "vibratoSpeed": 5, "vibratoAttack": 5},
       "rows": [{"row": "volume", "steps": [15, 14, 13, 12]}]}],
    "effects": {"circuit": {"model": "GameBoy"}, "echo": {"on": true, "time": 0.2, "repeat": 2, "volume": 25}}}},
  {"name": "Octave Lead", "category": "Lead", "preset": {"name": "Octave Lead", "explanation": "Pulse lead doubled an octave up, ping-pong echo",
    "oscillators": [
      {"layer": 1, "palette": ["Square25"], "knobs": {"vibratoOn": true, "vibratoDelay": true, "vibratoDepth": 0.3, "vibratoSpeed": 6, "vibratoAttack": 4},
       "rows": [{"row": "volume", "steps": [15, 14, 13, 12]}]},
      {"layer": 2, "palette": ["Square12.5"], "knobs": {"vibratoOn": true, "vibratoDelay": true, "vibratoDepth": 0.3, "vibratoSpeed": 6, "vibratoAttack": 4},
       "rows": [{"row": "volume", "steps": [12, 11, 10, 9]}]}],
    "effects": {"echo": {"on": true, "time": 0.33, "repeat": 3, "volume": 40, "pingPong": true}},
    "layers": {"L2": {"enable": true, "level": 45, "detuneSemi": 12}}}},
  {"name": "Scoop Lead", "category": "Lead", "preset": {"name": "Scoop Lead", "explanation": "Bends up a whole tone into every note, then a deep late vibrato",
    "oscillators": [
      {"layer": 1, "palette": ["Square50"], "knobs": {"vibratoOn": true, "vibratoDelay": true, "vibratoDepth": 0.6, "vibratoSpeed": 6, "vibratoAttack": 8},
       "rows": [{"row": "volume", "steps": [15, 14, 13, 12, 11]},
                {"row": "pitch", "steps": [-200, -150, -100, -60, -30, -10, 0], "smooth": true}]}],
    "effects": {"circuit": {"model": "PSG"}, "reverb": {"mix": 20}}}},
  {"name": "Lo-Fi Lead", "category": "Lead", "preset": {"name": "Lo-Fi Lead", "explanation": "Square crushed to 4 bits at 8 kHz, gritty and small",
    "oscillators": [
      {"layer": 1, "palette": ["Square50"], "knobs": {"vibratoOn": true, "vibratoDepth": 0.2, "vibratoSpeed": 7},
       "rows": [{"row": "volume", "steps": [15, 13, 12, 11]}]}],
    "effects": {"circuit": {"bits": 4, "rate": 8000}, "filter": {"hiCutOn": true, "hiCut": 6000}}}},
  {"name": "Trill Lead", "category": "Lead", "preset": {"name": "Trill Lead", "explanation": "Fast whole-tone trill on every note, triangle tone",
    "oscillators": [
      {"layer": 1, "palette": ["Triangle"],
       "rows": [{"row": "volume", "steps": [15, 14, 13]},
                {"row": "arpeggio", "steps": [0, 2], "loop": [0, 1], "stepMs": 45}]}],
    "effects": {"circuit": {"model": "NES"}, "echo": {"on": true, "time": 0.25, "repeat": 2, "volume": 30}}}},
  {"name": "Echo Triangle", "category": "Lead", "preset": {"name": "Echo Triangle", "explanation": "Soft triangle lead with a long ping-pong echo and reverb",
    "oscillators": [
      {"layer": 1, "palette": ["Triangle"], "knobs": {"vibratoOn": true, "vibratoDelay": true, "vibratoDepth": 0.3, "vibratoSpeed": 5, "vibratoAttack": 6},
       "rows": [{"row": "volume", "steps": [15, 14, 13, 12]}]}],
    "effects": {"echo": {"on": true, "time": 0.4, "repeat": 4, "volume": 50, "pingPong": true}, "reverb": {"size": 70, "mix": 25}}}},
  {"name": "NES Tri Bass", "category": "Bass", "preset": {"name": "NES Tri Bass", "explanation": "Plain full-volume triangle bass, NES circuit",
    "oscillators": [
      {"layer": 1, "palette": ["Triangle"], "rows": [{"row": "volume", "steps": [15]}]}],
    "effects": {"circuit": {"model": "NES"}}}},
  {"name": "Pluck Bass", "category": "Bass", "preset": {"name": "Pluck Bass", "explanation": "Square bass with a resonant low-pass that closes fast",
    "oscillators": [
      {"layer": 1, "palette": ["Square50"], "knobs": {"filterType": "LowPass", "resonance": 50, "cutoffKeytrack": 40},
       "rows": [{"row": "volume", "shape": "decay", "length": 24, "strength": 1},
                {"row": "cutoff", "steps": [90, 70, 56, 46, 40, 36, 33, 30], "smooth": true}]}]}},
  {"name": "Sub Octave Bass", "category": "Bass", "preset": {"name": "Sub Octave Bass", "explanation": "Thin pulse on top of a sine one octave down",
    "oscillators": [
      {"layer": 1, "palette": ["Square12.5"], "rows": [{"row": "volume", "steps": [15, 13, 11, 10, 9]}]},
      {"layer": 2, "palette": ["Sine"], "rows": [{"row": "volume", "steps": [15]}]}],
    "layers": {"L2": {"enable": true, "level": 90, "detuneSemi": -12}}}},
  {"name": "Slap Bass", "category": "Bass", "preset": {"name": "Slap Bass", "explanation": "Octave-up pop on the attack, then the root",
    "oscillators": [
      {"layer": 1, "palette": ["Square25", "Square50"],
       "rows": [{"row": "volume", "steps": [15, 11, 14, 13, 12, 11, 10, 9, 8, 7, 6, 5]},
                {"row": "arpeggio", "steps": [12, 0]},
                {"row": "wave", "steps": ["A", "B"]}]}],
    "effects": {"circuit": {"model": "GameBoy"}}}},
  {"name": "Acid Bass", "category": "Bass", "preset": {"name": "Acid Bass", "explanation": "Saw through a screaming low-pass, harder notes open it more",
    "oscillators": [
      {"layer": 1, "palette": ["Saw"], "knobs": {"filterType": "LowPass", "resonance": 80, "cutoffKeytrack": 30, "cutoffDepth": 90, "velocitySense": 100},
       "rows": [{"row": "volume", "steps": [15, 14, 13, 12, 11]},
                {"row": "cutoff", "steps": [85, 70, 58, 48, 40, 34, 30, 27, 25], "smooth": true}]}],
    "effects": {"circuit": {"model": "C64", "drive": 40}}}},
  {"name": "Growl Bass", "category": "Bass", "preset": {"name": "Growl Bass", "explanation": "Detuned saw and pulse with a fast looping wah",
    "oscillators": [
      {"layer": 1, "palette": ["Saw"], "knobs": {"filterType": "LowPass", "resonance": 55, "cutoffKeytrack": 40},
       "rows": [{"row": "volume", "steps": [15]},
                {"row": "cutoff", "shape": "wah", "length": 8, "strength": 0.6, "loop": [0, 7], "stepMs": 25, "smooth": true}]},
      {"layer": 2, "palette": ["Square25"], "rows": [{"row": "volume", "steps": [15]}]}],
    "effects": {"circuit": {"drive": 30}},
    "layers": {"L2": {"enable": true, "level": 55, "detuneCent": 12}}}},
  {"name": "Wave Bass", "category": "Bass", "preset": {"name": "Wave Bass", "explanation": "Buzzy custom wave bass with a short punch",
    "oscillators": [
      {"layer": 1, "palette": [{"custom": [15, 14, 13, 12, 11, 10, 9, 8, 15, 14, 13, 12, 11, 10, 9, 8, 0, 1, 2, 3, 4, 5, 6, 7, 0, 1, 2, 3, 4, 5, 6, 7]}],
       "rows": [{"row": "volume", "steps": [15, 14, 12, 11, 10]}]}],
    "effects": {"circuit": {"model": "GameBoy"}}}},
  {"name": "Drop Bass", "category": "Bass", "preset": {"name": "Drop Bass", "explanation": "Pulse bass that dives down a fifth as it fades",
    "oscillators": [
      {"layer": 1, "palette": ["Square25"],
       "rows": [{"row": "volume", "shape": "decay", "length": 32, "strength": 1, "stepMs": 25},
                {"row": "pitch", "steps": [0, 0, 0, 0, -50, -100, -200, -300, -400, -500, -600, -700], "stepMs": 25, "smooth": true}]}]}},
  {"name": "Minor Arp", "category": "Backing", "preset": {"name": "Minor Arp", "explanation": "Fast minor arpeggio with the octave on one key, PSG circuit",
    "oscillators": [
      {"layer": 1, "palette": ["Square25"],
       "rows": [{"row": "volume", "steps": [15, 14, 13, 12]},
                {"row": "arpeggio", "steps": [0, 3, 7, 12], "loop": [0, 3], "stepMs": 50}]}],
    "effects": {"circuit": {"model": "PSG"}, "reverb": {"mix": 15}}}},
  {"name": "Sync Arp 16th", "category": "Backing", "preset": {"name": "Sync Arp 16th", "explanation": "Root-fifth-octave arpeggio locked to 1/16 notes of the host tempo",
    "oscillators": [
      {"layer": 1, "palette": ["Square50"],
       "rows": [{"row": "volume", "steps": [15, 12, 10, 9], "loop": [0, 3], "tempoSync": true, "division": 16},
                {"row": "arpeggio", "steps": [0, 7, 12, 7], "loop": [0, 3], "tempoSync": true, "division": 16}]}],
    "effects": {"echo": {"on": true, "time": 0.375, "repeat": 2, "volume": 30, "pingPong": true}}}},
  {"name": "Power Stab", "category": "Backing", "preset": {"name": "Power Stab", "explanation": "Short power chord stab: root and fifth on two layers",
    "oscillators": [
      {"layer": 1, "palette": ["Square25"], "rows": [{"row": "volume", "shape": "decay", "length": 14, "strength": 1}]},
      {"layer": 2, "palette": ["Square25"], "rows": [{"row": "volume", "shape": "decay", "length": 14, "strength": 1}]}],
    "effects": {"circuit": {"model": "NES"}, "reverb": {"mix": 20}},
    "layers": {"L1": {"pan": -25}, "L2": {"enable": true, "level": 80, "detuneSemi": 7, "pan": 25}}}},
  {"name": "Octave Bounce", "category": "Backing", "preset": {"name": "Octave Bounce", "explanation": "Root and octave bouncing in 1/16 notes, good for disco bass lines",
    "oscillators": [
      {"layer": 1, "palette": ["Square12.5"],
       "rows": [{"row": "volume", "steps": [15, 11], "loop": [0, 1], "tempoSync": true, "division": 16},
                {"row": "arpeggio", "steps": [0, 12], "loop": [0, 1], "tempoSync": true, "division": 16}]}],
    "effects": {"circuit": {"model": "GameBoy"}}}},)JSON",
R"JSON(  {"name": "Maj7 Arp", "category": "Backing", "preset": {"name": "Maj7 Arp", "explanation": "Dreamy major seventh arpeggio with chorus and reverb",
    "oscillators": [
      {"layer": 1, "palette": ["Triangle"],
       "rows": [{"row": "volume", "steps": [15, 14, 13]},
                {"row": "arpeggio", "steps": [0, 4, 7, 11], "loop": [0, 3], "stepMs": 40}]}],
    "effects": {"chorus": {"mix": 35, "depth": 40}, "reverb": {"size": 70, "mix": 30}}}},
  {"name": "Sus4 Arp", "category": "Backing", "preset": {"name": "Sus4 Arp", "explanation": "Suspended arpeggio in 1/32 notes, PSG circuit",
    "oscillators": [
      {"layer": 1, "palette": ["Square25"],
       "rows": [{"row": "volume", "steps": [14, 13, 12]},
                {"row": "arpeggio", "steps": [0, 5, 7, 12], "loop": [0, 3], "tempoSync": true, "division": 32}]}],
    "effects": {"circuit": {"model": "PSG"}}}},
  {"name": "Gate Chord", "category": "Backing", "preset": {"name": "Gate Chord", "explanation": "Major chord arpeggio chopped by a 1/16 volume gate",
    "oscillators": [
      {"layer": 1, "palette": ["Square50"],
       "rows": [{"row": "volume", "steps": [15, 15, 2, 2], "loop": [0, 3], "tempoSync": true, "division": 32},
                {"row": "arpeggio", "shape": "arp_major", "length": 3, "strength": 0.3, "stepMs": 30}]}],
    "effects": {"circuit": {"model": "NES"}, "reverb": {"mix": 15}}}},
  {"name": "Brass Section", "category": "Backing", "preset": {"name": "Brass Section", "explanation": "Two pulses with a soft swell and a late vibrato, chorus for width",
    "oscillators": [
      {"layer": 1, "palette": ["Square25"], "knobs": {"releaseTime": 200, "vibratoOn": true, "vibratoDelay": true, "vibratoDepth": 0.3, "vibratoSpeed": 6, "vibratoAttack": 6},
       "rows": [{"row": "volume", "steps": [6, 10, 13, 15, 14, 13, 12]},
                {"row": "pitch", "steps": [-40, -20, -5, 0], "smooth": true}]},
      {"layer": 2, "palette": ["Square12.5"], "knobs": {"releaseTime": 200, "vibratoOn": true, "vibratoDelay": true, "vibratoDepth": 0.3, "vibratoSpeed": 6, "vibratoAttack": 6},
       "rows": [{"row": "volume", "steps": [6, 10, 13, 15, 14, 13, 12]}]}],
    "effects": {"chorus": {"mix": 30}, "reverb": {"mix": 20}},
    "layers": {"L1": {"detuneCent": -5}, "L2": {"enable": true, "level": 60, "detuneCent": 5}}}},
  {"name": "Diminished Arp", "category": "Backing", "preset": {"name": "Diminished Arp", "explanation": "Tense diminished arpeggio for danger and boss scenes",
    "oscillators": [
      {"layer": 1, "palette": ["Square12.5"],
       "rows": [{"row": "volume", "steps": [15, 14, 13]},
                {"row": "arpeggio", "steps": [0, 3, 6, 9], "loop": [0, 3], "stepMs": 45}]}],
    "effects": {"circuit": {"model": "NES"}, "echo": {"on": true, "time": 0.2, "repeat": 2, "volume": 30}}}},
  {"name": "Glass Pad", "category": "Synth & Pad", "preset": {"name": "Glass Pad", "explanation": "Triangle and an octave-up sine fade in slowly, wide chorus and big reverb",
    "oscillators": [
      {"layer": 1, "palette": ["Triangle"], "knobs": {"releaseTime": 800}, "rows": [{"row": "volume", "shape": "swell", "length": 20, "strength": 1, "stepMs": 60}]},
      {"layer": 2, "palette": ["Sine"], "knobs": {"releaseTime": 800}, "rows": [{"row": "volume", "shape": "swell", "length": 20, "strength": 0.8, "stepMs": 80}]}],
    "effects": {"chorus": {"mix": 50, "depth": 50, "width": 100}, "reverb": {"size": 90, "mix": 40}},
    "layers": {"L2": {"enable": true, "level": 60, "detuneSemi": 12, "detuneCent": 4}}}},
  {"name": "Choir Pad", "category": "Synth & Pad", "preset": {"name": "Choir Pad", "explanation": "Vowel-like custom wave through a band-pass, slow swell and reverb",
    "oscillators": [
      {"layer": 1, "palette": [{"custom": [8, 12, 15, 15, 13, 10, 8, 7, 8, 10, 11, 10, 8, 6, 5, 6, 8, 10, 11, 10, 8, 6, 5, 6, 7, 5, 2, 0, 0, 2, 4, 6]}],
       "knobs": {"releaseTime": 700, "filterType": "BandPass", "resonance": 35, "cutoffKeytrack": 50, "vibratoOn": true, "vibratoDelay": true, "vibratoDepth": 0.25, "vibratoSpeed": 5, "vibratoAttack": 8},
       "rows": [{"row": "volume", "shape": "swell", "length": 16, "strength": 1, "stepMs": 50},
                {"row": "cutoff", "steps": [55]}]}],
    "effects": {"chorus": {"mix": 45, "depth": 40, "width": 90}, "reverb": {"size": 85, "mix": 40}},
    "layers": {"master": {"volume": -12}}}},
  {"name": "PWM Strings", "category": "Synth & Pad", "preset": {"name": "PWM Strings", "explanation": "Slowly cycling pulse widths with a swell, like strings",
    "oscillators": [
      {"layer": 1, "palette": ["Square50", "Square25", "Square12.5", "Square25"], "knobs": {"releaseTime": 500, "vibratoOn": true, "vibratoDepth": 0.15, "vibratoSpeed": 5},
       "rows": [{"row": "volume", "shape": "swell", "length": 12, "strength": 1, "stepMs": 50},
                {"row": "wave", "steps": ["A", "B", "C", "D"], "loop": [0, 3], "stepMs": 120}]}],
    "effects": {"chorus": {"mix": 50, "depth": 60, "width": 100}, "reverb": {"size": 75, "mix": 30}}}},
  {"name": "Dark Saw Pad", "category": "Synth & Pad", "preset": {"name": "Dark Saw Pad", "explanation": "Saw pad whose low-pass opens over two seconds",
    "oscillators": [
      {"layer": 1, "palette": ["Saw"], "knobs": {"releaseTime": 900, "filterType": "LowPass", "resonance": 25, "cutoffKeytrack": 40},
       "rows": [{"row": "volume", "shape": "swell", "length": 10, "strength": 1, "stepMs": 60},
                {"row": "cutoff", "steps": [35, 40, 45, 50, 55, 60, 65, 70], "stepMs": 150, "smooth": true}]},
      {"layer": 2, "palette": ["Saw"], "knobs": {"releaseTime": 900, "filterType": "LowPass", "resonance": 25, "cutoffKeytrack": 40},
       "rows": [{"row": "volume", "shape": "swell", "length": 10, "strength": 1, "stepMs": 60},
                {"row": "cutoff", "steps": [35, 40, 45, 50, 55, 60, 65, 70], "stepMs": 150, "smooth": true}]}],
    "effects": {"reverb": {"size": 85, "damping": 60, "mix": 35}},
    "layers": {"L1": {"pan": -40, "detuneCent": -10}, "L2": {"enable": true, "level": 90, "pan": 40, "detuneCent": 10}, "master": {"volume": -16}}}},
  {"name": "Tremolo Organ", "category": "Synth & Pad", "preset": {"name": "Tremolo Organ", "explanation": "Square organ with an octave above and a looping tremolo",
    "oscillators": [
      {"layer": 1, "palette": ["Square50"], "rows": [{"row": "volume", "shape": "tremolo", "length": 4, "strength": 0.4, "loop": [0, 3], "stepMs": 35}]},
      {"layer": 2, "palette": ["Square50"], "rows": [{"row": "volume", "shape": "tremolo", "length": 4, "strength": 0.4, "loop": [0, 3], "stepMs": 35}]}],
    "effects": {"circuit": {"model": "PSG"}, "reverb": {"mix": 20}},
    "layers": {"L2": {"enable": true, "level": 45, "detuneSemi": 12}}}},
  {"name": "Space Pad", "category": "Synth & Pad", "preset": {"name": "Space Pad", "explanation": "Saw plus a fifth-up triangle, long ping-pong echo and a huge reverb",
    "oscillators": [
      {"layer": 1, "palette": ["Saw"], "knobs": {"releaseTime": 1200, "filterType": "LowPass", "resonance": 20, "cutoffKeytrack": 50},
       "rows": [{"row": "volume", "shape": "swell", "length": 16, "strength": 1, "stepMs": 70},
                {"row": "cutoff", "steps": [45]}]},
      {"layer": 2, "palette": ["Triangle"], "knobs": {"releaseTime": 1200}, "rows": [{"row": "volume", "shape": "swell", "length": 16, "strength": 1, "stepMs": 90}]}],
    "effects": {"echo": {"on": true, "time": 0.5, "repeat": 3, "volume": 45, "pingPong": true}, "reverb": {"size": 100, "damping": 30, "mix": 50}},
    "layers": {"L2": {"enable": true, "level": 55, "detuneSemi": 7}}}},
  {"name": "Chip Piano", "category": "Keys & Bells", "preset": {"name": "Chip Piano", "explanation": "Pulse piano: bright attack that mellows as it fades",
    "oscillators": [
      {"layer": 1, "palette": ["Square25", "Square12.5"], "knobs": {"filterType": "LowPass", "cutoffKeytrack": 60, "velocitySense": 100},
       "rows": [{"row": "volume", "shape": "decay", "length": 32, "strength": 1, "stepMs": 30},
                {"row": "wave", "steps": ["A", "A", "A", "B"]},
                {"row": "cutoff", "steps": [100, 85, 72, 62, 55, 50], "stepMs": 60, "smooth": true}]}],
    "effects": {"reverb": {"mix": 20}}}},
  {"name": "Music Box", "category": "Keys & Bells", "preset": {"name": "Music Box", "explanation": "Triangle with a faint two-octave sine on top, echo and reverb",
    "oscillators": [
      {"layer": 1, "palette": ["Triangle"], "rows": [{"row": "volume", "shape": "decay", "length": 32, "strength": 1, "stepMs": 25}]},
      {"layer": 2, "palette": ["Sine"], "rows": [{"row": "volume", "shape": "decay", "length": 16, "strength": 1, "stepMs": 25}]}],
    "effects": {"echo": {"on": true, "time": 0.28, "repeat": 2, "volume": 30}, "reverb": {"size": 65, "mix": 30}},
    "layers": {"L2": {"enable": true, "level": 35, "detuneSemi": 24}}}},
  {"name": "Marimba", "category": "Keys & Bells", "preset": {"name": "Marimba", "explanation": "Short woody sine hit with a tiny pitch blip",
    "oscillators": [
      {"layer": 1, "palette": ["Sine"],
       "rows": [{"row": "volume", "shape": "decay", "length": 12, "strength": 1, "stepMs": 25},
                {"row": "pitch", "steps": [40, 10, 0]}]},
      {"layer": 2, "palette": ["Triangle"], "rows": [{"row": "volume", "shape": "decay", "length": 4, "strength": 0.8}]}],
    "effects": {"reverb": {"mix": 20}},
    "layers": {"L2": {"enable": true, "level": 30, "detuneSemi": 24}}}},)JSON",
R"JSON(  {"name": "Chip E.Piano", "category": "Keys & Bells", "preset": {"name": "Chip E.Piano", "explanation": "Sine body with a short octave-up tine, chorus",
    "oscillators": [
      {"layer": 1, "palette": ["Sine"], "rows": [{"row": "volume", "shape": "decay", "length": 32, "strength": 1, "stepMs": 45}]},
      {"layer": 2, "palette": ["Square12.5"], "rows": [{"row": "volume", "steps": [12, 8, 5, 3, 2, 1, 0]}]}],
    "effects": {"chorus": {"mix": 40, "depth": 35, "width": 80}, "reverb": {"mix": 15}},
    "layers": {"L2": {"enable": true, "level": 30, "detuneSemi": 12}}}},
  {"name": "Glockenspiel", "category": "Keys & Bells", "preset": {"name": "Glockenspiel", "explanation": "Two sines a tenth apart ring like a metal bar",
    "oscillators": [
      {"layer": 1, "palette": ["Sine"], "rows": [{"row": "volume", "shape": "decay", "length": 32, "strength": 1, "stepMs": 35}]},
      {"layer": 2, "palette": ["Sine"], "rows": [{"row": "volume", "shape": "decay", "length": 10, "strength": 1, "stepMs": 25}]}],
    "effects": {"reverb": {"size": 60, "mix": 30}},
    "layers": {"L1": {"detuneSemi": 12}, "L2": {"enable": true, "level": 40, "detuneSemi": 24, "detuneCent": 30}}}},
  {"name": "Harpsichord", "category": "Keys & Bells", "preset": {"name": "Harpsichord", "explanation": "Thin pulse plus an octave-up saw through a high-pass, plucky",
    "oscillators": [
      {"layer": 1, "palette": ["Square12.5"], "rows": [{"row": "volume", "shape": "decay", "length": 24, "strength": 1, "stepMs": 30}]},
      {"layer": 2, "palette": ["Saw"], "knobs": {"filterType": "HighPass", "cutoffKeytrack": 50},
       "rows": [{"row": "volume", "shape": "decay", "length": 16, "strength": 1, "stepMs": 30},
                {"row": "cutoff", "steps": [35]}]}],
    "effects": {"reverb": {"mix": 15}},
    "layers": {"L2": {"enable": true, "level": 45, "detuneSemi": 12}}}},
  {"name": "Chip Organ", "category": "Keys & Bells", "preset": {"name": "Chip Organ", "explanation": "Drawbar-like custom wave, steady volume, light chorus",
    "oscillators": [
      {"layer": 1, "palette": [{"custom": [8, 12, 14, 15, 14, 13, 12, 12, 12, 12, 11, 10, 9, 8, 8, 8, 8, 8, 7, 6, 5, 4, 4, 4, 4, 3, 2, 1, 0, 1, 2, 4]}],
       "rows": [{"row": "volume", "steps": [15]}]}],
    "effects": {"chorus": {"mix": 30, "rate": 5, "depth": 30}, "reverb": {"mix": 15}}}},
  {"name": "Deep Kick", "category": "Drums", "preset": {"name": "Deep Kick", "explanation": "Triangle diving two octaves with a short noise click on top",
    "oscillators": [
      {"layer": 1, "palette": ["Triangle"],
       "rows": [{"row": "volume", "shape": "decay", "length": 12, "strength": 1},
                {"row": "pitch", "steps": [1200, 700, 300, 0, -300, -600, -900, -1200]}]},
      {"layer": 2, "palette": ["NoiseShort"], "rows": [{"row": "volume", "steps": [15, 6, 0]}]}],
    "layers": {"L2": {"enable": true, "level": 50}}}},
  {"name": "Punch Kick", "category": "Drums", "preset": {"name": "Punch Kick", "explanation": "Square kick with a fast pitch drop and low-pass, short and tight",
    "oscillators": [
      {"layer": 1, "palette": ["Square50"], "knobs": {"filterType": "LowPass"},
       "rows": [{"row": "volume", "steps": [15, 14, 11, 8, 5, 3, 1, 0]},
                {"row": "pitch", "steps": [1200, 500, 0, -500, -900, -1200]},
                {"row": "cutoff", "steps": [60, 40, 25, 15]}]}]}},
  {"name": "Tight Snare", "category": "Drums", "preset": {"name": "Tight Snare", "explanation": "White noise crack over a short dropping square body",
    "oscillators": [
      {"layer": 1, "palette": ["NoiseWhite"], "rows": [{"row": "volume", "steps": [15, 13, 10, 7, 5, 3, 2, 1, 0]}]},
      {"layer": 2, "palette": ["Square25"],
       "rows": [{"row": "volume", "steps": [14, 9, 4, 0]},
                {"row": "pitch", "steps": [400, 0, -400, -800]}]}],
    "effects": {"reverb": {"mix": 15}},
    "layers": {"L2": {"enable": true, "level": 60}}}},
  {"name": "Noise Clap", "category": "Drums", "preset": {"name": "Noise Clap", "explanation": "Three quick noise bursts through a band-pass, short room",
    "oscillators": [
      {"layer": 1, "palette": ["NoiseWhite"], "knobs": {"filterType": "BandPass", "resonance": 30},
       "rows": [{"row": "volume", "steps": [15, 0, 14, 0, 15, 11, 8, 6, 4, 3, 2, 1, 0]},
                {"row": "cutoff", "steps": [62]}]}],
    "effects": {"reverb": {"size": 40, "mix": 25}},
    "layers": {"master": {"volume": -14}}}},
  {"name": "Closed Hat", "category": "Drums", "preset": {"name": "Closed Hat", "explanation": "Very short high-passed white noise",
    "oscillators": [
      {"layer": 1, "palette": ["NoiseWhite"], "knobs": {"filterType": "HighPass"},
       "rows": [{"row": "volume", "steps": [13, 7, 3, 1, 0]},
                {"row": "cutoff", "steps": [80]}]}],
    "layers": {"master": {"volume": -12}}}},
  {"name": "Open Hat", "category": "Drums", "preset": {"name": "Open Hat", "explanation": "High-passed noise with a longer tail",
    "oscillators": [
      {"layer": 1, "palette": ["NoiseWhite"], "knobs": {"filterType": "HighPass"},
       "rows": [{"row": "volume", "shape": "decay", "length": 24, "strength": 0.85},
                {"row": "cutoff", "steps": [75]}]}],
    "layers": {"master": {"volume": -12}}}},
  {"name": "Chip Tom", "category": "Drums", "preset": {"name": "Chip Tom", "explanation": "Triangle tom that falls an octave, play it on different keys",
    "oscillators": [
      {"layer": 1, "palette": ["Triangle"],
       "rows": [{"row": "volume", "shape": "decay", "length": 16, "strength": 1, "stepMs": 22},
                {"row": "pitch", "shape": "pitch_down", "length": 12, "strength": 1, "stepMs": 22}]},
      {"layer": 2, "palette": ["NoiseLong"], "rows": [{"row": "volume", "steps": [10, 4, 0]}]}],
    "layers": {"L2": {"enable": true, "level": 40}}}},
  {"name": "Crash", "category": "Drums", "preset": {"name": "Crash", "explanation": "Long high-passed metallic noise with reverb",
    "oscillators": [
      {"layer": 1, "palette": ["NoiseLong"], "knobs": {"filterType": "HighPass"},
       "rows": [{"row": "volume", "shape": "decay", "length": 32, "strength": 1, "stepMs": 55},
                {"row": "cutoff", "steps": [55]}]}],
    "effects": {"reverb": {"size": 70, "mix": 30}}}},
  {"name": "Rim Click", "category": "Drums", "preset": {"name": "Rim Click", "explanation": "Tiny pulse click with a pitch snap, for rims and sticks",
    "oscillators": [
      {"layer": 1, "palette": ["Square12.5"],
       "rows": [{"row": "volume", "steps": [15, 8, 3, 0]},
                {"row": "pitch", "steps": [1200, 600, 0]}]}],
    "layers": {"L1": {"detuneSemi": 12}}}},
  {"name": "Cowbell", "category": "Drums", "preset": {"name": "Cowbell", "explanation": "Two squares a fifth apart through a band-pass",
    "oscillators": [
      {"layer": 1, "palette": ["Square50"], "knobs": {"filterType": "BandPass", "resonance": 40, "cutoffKeytrack": 100},
       "rows": [{"row": "volume", "steps": [15, 12, 10, 8, 7, 6, 5, 4, 3, 2, 2, 1, 1, 0]},
                {"row": "cutoff", "steps": [50]}]},
      {"layer": 2, "palette": ["Square50"], "knobs": {"filterType": "BandPass", "resonance": 40, "cutoffKeytrack": 100},
       "rows": [{"row": "volume", "steps": [15, 12, 10, 8, 7, 6, 5, 4, 3, 2, 2, 1, 1, 0]},
                {"row": "cutoff", "steps": [50]}]}],
    "layers": {"L2": {"enable": true, "level": 80, "detuneSemi": 7, "detuneCent": -20}}}},
  {"name": "Shaker", "category": "Drums", "preset": {"name": "Shaker", "explanation": "Rough noise that rises then falls, high-passed",
    "oscillators": [
      {"layer": 1, "palette": ["NoiseRough"], "knobs": {"filterType": "HighPass"},
       "rows": [{"row": "volume", "steps": [4, 9, 13, 11, 7, 4, 2, 1, 0]},
                {"row": "cutoff", "steps": [70]}]}],
    "layers": {"master": {"volume": -13}}}},
  {"name": "Laser", "category": "SFX", "preset": {"name": "Laser", "explanation": "Pitch keeps falling while the square fades, pew pew",
    "oscillators": [
      {"layer": 1, "palette": ["Square50"],
       "rows": [{"row": "volume", "shape": "decay", "length": 20, "strength": 1},
                {"row": "pitch", "steps": [1200, -150], "loop": [1, 1], "mode": "accumulate"}]}]}},
  {"name": "Coin Get", "category": "SFX", "preset": {"name": "Coin Get", "explanation": "Short note then a fourth up that rings out",
    "oscillators": [
      {"layer": 1, "palette": ["Square50"],
       "rows": [{"row": "volume", "steps": [15, 15, 15, 15, 15, 14, 13, 12, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1, 0], "stepMs": 30},
                {"row": "arpeggio", "steps": [0, 0, 0, 5], "stepMs": 30}]}],
    "effects": {"circuit": {"model": "NES"}}}},
  {"name": "Jump", "category": "SFX", "preset": {"name": "Jump", "explanation": "Pulse that sweeps upward as it fades",
    "oscillators": [
      {"layer": 1, "palette": ["Square25"],
       "rows": [{"row": "volume", "shape": "decay", "length": 18, "strength": 1},
                {"row": "pitch", "steps": [0, 120], "loop": [1, 1], "mode": "accumulate"}]}],
    "effects": {"circuit": {"model": "NES"}}}},
  {"name": "Power Up", "category": "SFX", "preset": {"name": "Power Up", "explanation": "Rising major arpeggio over two octaves",
    "oscillators": [
      {"layer": 1, "palette": ["Square25"],
       "rows": [{"row": "volume", "steps": [15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 12, 9, 6, 3, 0], "stepMs": 35},
                {"row": "arpeggio", "steps": [0, 4, 7, 12, 4, 7, 12, 16, 7, 12, 16, 19, 24], "stepMs": 35}]}],
    "effects": {"circuit": {"model": "NES"}, "echo": {"on": true, "time": 0.15, "repeat": 2, "volume": 30}}}},)JSON",
R"JSON(  {"name": "Explosion", "category": "SFX", "preset": {"name": "Explosion", "explanation": "Long noise that sinks and darkens, crushed bits",
    "oscillators": [
      {"layer": 1, "palette": ["NoiseLong"], "knobs": {"filterType": "LowPass", "resonance": 20},
       "rows": [{"row": "volume", "shape": "decay", "length": 32, "strength": 1, "stepMs": 40},
                {"row": "pitch", "steps": [0, -40], "loop": [1, 1], "mode": "accumulate", "stepMs": 40},
                {"row": "cutoff", "shape": "decay", "length": 32, "strength": 1, "stepMs": 40, "smooth": true}]}],
    "effects": {"circuit": {"bits": 6, "drive": 30}, "reverb": {"size": 60, "mix": 25}}}},
  {"name": "Siren", "category": "SFX", "preset": {"name": "Siren", "explanation": "Smooth looping pitch up and down by a fifth",
    "oscillators": [
      {"layer": 1, "palette": ["Square50"],
       "rows": [{"row": "volume", "steps": [15]},
                {"row": "pitch", "steps": [0, 700], "loop": [0, 1], "stepMs": 400, "smooth": true}]}],
    "effects": {"circuit": {"model": "PSG"}}}},
  {"name": "Noise Riser", "category": "SFX", "preset": {"name": "Noise Riser", "explanation": "White noise swells while a high-pass sweeps up, for build-ups",
    "oscillators": [
      {"layer": 1, "palette": ["NoiseWhite"], "knobs": {"filterType": "HighPass", "resonance": 25},
       "rows": [{"row": "volume", "shape": "swell", "length": 32, "strength": 1, "stepMs": 100},
                {"row": "cutoff", "shape": "swell", "length": 32, "strength": 0.9, "stepMs": 120, "smooth": true}]}],
    "effects": {"reverb": {"size": 70, "mix": 30}}}},
  {"name": "Menu Blip", "category": "SFX", "preset": {"name": "Menu Blip", "explanation": "Tiny octave blip for cursors and menus",
    "oscillators": [
      {"layer": 1, "palette": ["Square12.5"],
       "rows": [{"row": "volume", "steps": [14, 14, 8, 3, 0], "stepMs": 20},
                {"row": "arpeggio", "steps": [0, 12], "stepMs": 20}]}],
    "effects": {"circuit": {"model": "GameBoy"}}}},
  {"name": "Damage Hit", "category": "SFX", "preset": {"name": "Damage Hit", "explanation": "Noise crunch over a pulse falling an octave",
    "oscillators": [
      {"layer": 1, "palette": ["Square25"],
       "rows": [{"row": "volume", "shape": "decay", "length": 10, "strength": 1, "stepMs": 25},
                {"row": "pitch", "shape": "pitch_down", "length": 10, "strength": 1, "stepMs": 25}]},
      {"layer": 2, "palette": ["NoiseShort"], "rows": [{"row": "volume", "shape": "decay", "length": 8, "strength": 1}]}],
    "effects": {"circuit": {"model": "NES"}},
    "layers": {"L2": {"enable": true, "level": 70}}}}
])JSON"};

const Array<var>& presets() {
  static const Array<var> parsed = [] {
    String text;
    for (const auto* chunk : FACTORY_PRESETS_JSON) {
      text << chunk << "\n";
    }
    const auto json = JSON::parse(text);
    jassert(json.isArray());
    return json.isArray() ? *json.getArray() : Array<var>();
  }();
  return parsed;
}
}  // namespace

namespace FactoryPresets {
int count() { return presets().size(); }

String getName(int index) {
  return isPositiveAndBelow(index, count()) ? presets()[index]["name"].toString() : String();
}

String getCategory(int index) {
  return isPositiveAndBelow(index, count()) ? presets()[index]["category"].toString() : String();
}

StringArray categories() { return {"Lead", "Bass", "Backing", "Synth & Pad", "Keys & Bells", "Drums", "SFX"}; }

var getParams(int index) { return isPositiveAndBelow(index, count()) ? presets()[index]["params"] : var(); }

var getPreset(int index) { return isPositiveAndBelow(index, count()) ? presets()[index]["preset"] : var(); }
}  // namespace FactoryPresets

bool normalisedFromVar(const RangedAudioParameter& param, const var& value, float& normalised) {
  float plain = 0.0f;
  if (auto* choice = dynamic_cast<const AudioParameterChoice*>(&param)) {
    const auto index = choice->choices.indexOf(value.toString());
    if (!value.isString() || index < 0) {
      return false;
    }
    plain = (float)index;
  } else if (dynamic_cast<const AudioParameterBool*>(&param) != nullptr) {
    if (!value.isBool()) {
      return false;
    }
    plain = (bool)value ? 1.0f : 0.0f;
  } else {
    if (!(value.isDouble() || value.isInt() || value.isInt64())) {
      return false;
    }
    plain = param.getNormalisableRange().snapToLegalValue((float)(double)value);
  }
  normalised = param.convertTo0to1(plain);
  return true;
}

bool setParameterFromVar(RangedAudioParameter& param, const var& value) {
  float normalised = 0.0f;
  if (!normalisedFromVar(param, value, normalised)) {
    return false;
  }
  param.setValueNotifyingHost(normalised);
  return true;
}

var varFromParameter(const RangedAudioParameter& param) {
  const float plain = param.convertFrom0to1(param.getValue());
  if (auto* choice = dynamic_cast<const AudioParameterChoice*>(&param)) {
    return choice->choices[roundToInt(plain)];
  }
  if (dynamic_cast<const AudioParameterBool*>(&param) != nullptr) {
    return plain >= 0.5f;
  }
  if (dynamic_cast<const AudioParameterInt*>(&param) != nullptr) {
    return roundToInt(plain);
  }
  // 人が読める桁に丸める（読み戻して値が変わるなら丸めない）
  const double r = std::round((double)plain * 10000.0) / 10000.0;
  return juce::exactlyEqual((float)r, plain) ? r : (double)plain;
}
