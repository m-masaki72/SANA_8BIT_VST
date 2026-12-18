"""紹介動画の仕上げ: アプリのコマにズーム・枠・字幕・締めの絵を付け、演奏と解説の声を混ぜて MP4 にする。

使い方: python scripts/demo/compose.py <build/demo> <ja|en> <出力.mp4> <フォント.ttf> <アイコン.png>
読むもの（Tests/DemoVideo.cpp と narration.py が書く）:
  frames_<lang>/f%05d.png, audio_<lang>.wav, timeline_<lang>.json, lines_<lang>.json, voice/*.wav
"""

import json
import os
import subprocess
import sys
import tempfile
import wave

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

OUT_W, OUT_H = 1440, 930
MAX_ZOOM = 1.9         # 元の絵（1920 幅）から見て、どこまで寄るか
MOVE_FRAMES = 20       # カメラが動く長さ
MARK_FADE = 8          # 枠が出るまで
VOICE_DELAY = 0.15     # 場面が始まってから話し出すまで（秒）
PAD = 0.5              # 字幕を声より長く出す（秒）
ORANGE = (255, 171, 90)
CREDIT = "VOICEVOX:四国めたん"
PAGE_URL = "m-masaki72.github.io/SANA_8BIT_VST"
TWEET = os.environ.get("SANA_DEMO_STORY") == "tweet"


def smooth(t):
    t = min(max(t, 0.0), 1.0)
    return t * t * (3 - 2 * t)


def lerp_rect(a, b, t):
    return tuple(a[i] + (b[i] - a[i]) * t for i in range(4))


def camera_for(focus, width, height):
    """focus（x, y, w, h）が収まる、出力と同じ縦横比の切り抜き。寄りすぎない・はみ出さない"""
    x, y, w, h = focus
    aspect = OUT_W / OUT_H
    margin = 1.18
    cw = max(w * margin, h * margin * aspect, width / MAX_ZOOM)
    cw = min(cw, width)
    ch = cw / aspect
    if ch > height:
        ch = height
        cw = ch * aspect
    cx, cy = x + w / 2, y + h / 2
    left = min(max(cx - cw / 2, 0), width - cw)
    top = min(max(cy - ch / 2, 0), height - ch)
    return (left, top, cw, ch)


def read_wav(path):
    with wave.open(path, "rb") as w:
        rate, channels, n = w.getframerate(), w.getnchannels(), w.getnframes()
        data = np.frombuffer(w.readframes(n), dtype=np.int16).astype(np.float32) / 32768.0
    data = data.reshape(-1, channels)
    if channels == 1:
        data = np.repeat(data, 2, axis=1)
    if rate != 48000:
        raise SystemExit(f"{path}: {rate} Hz (48000 Hz only)")
    return data


def rms(x):
    loud = x[np.abs(x).max(axis=1) > 1e-3]
    return float(np.sqrt(np.mean(loud ** 2))) if len(loud) else 1.0


def mix_audio(directory, lang, scenes, lines, fps, total_frames, out_path):
    music = read_wav(os.path.join(directory, f"audio_{lang}.wav"))
    length = max(len(music), int(total_frames / fps * 48000))
    music = np.pad(music, ((0, length - len(music)), (0, 0)))
    music *= 10 ** (-23 / 20) / rms(music)
    voice = np.zeros_like(music)
    duck = np.ones(length, dtype=np.float32)
    for frame, key in scenes:
        line = lines.get(key)
        if not line or not line.get("wav"):
            continue
        v = read_wav(line["wav"])
        v *= 10 ** (-16 / 20) / rms(v)
        start = int((frame / fps + VOICE_DELAY) * 48000)
        end = min(start + len(v), length)
        voice[start:end] += v[: end - start]
        duck[max(0, start - 2400):end + 4800] = 0.4
    # 下げ・戻しを 80ms でなめらかに
    kernel = np.ones(3840, dtype=np.float32) / 3840
    duck = np.convolve(duck, kernel, mode="same")
    out = music * duck[:, None] + voice
    peak = float(np.abs(out).max())
    if peak > 0.95:
        out *= 0.95 / peak
    pcm = (np.clip(out, -1, 1) * 32767).astype(np.int16)
    with wave.open(out_path, "wb") as w:
        w.setnchannels(2)
        w.setsampwidth(2)
        w.setframerate(48000)
        w.writeframes(pcm.tobytes())


def wrap(draw, text, font, max_width):
    """日本語は文字ごと、英語は単語ごとに折り返す"""
    tokens = text.split(" ") if text.isascii() else list(text)
    joiner = " " if text.isascii() else ""
    lines, current = [], ""
    for token in tokens:
        trial = current + (joiner if current else "") + token
        if draw.textlength(trial, font=font) <= max_width or not current or token in "。、」』！？!?,.)":
            current = trial
        else:
            lines.append(current)
            current = token
    if current:
        lines.append(current)
    return lines


def draw_subtitle(img, text, font, alpha, centre=False):
    if not text or alpha <= 0:
        return
    layer = Image.new("RGBA", img.size, (0, 0, 0, 0))
    d = ImageDraw.Draw(layer)
    rows = wrap(d, text, font, OUT_W - 220)
    line_h = font.size + 14
    box_h = line_h * len(rows) + 30
    top = (OUT_H - box_h) // 2 if centre else OUT_H - box_h - 34
    widths = [d.textlength(r, font=font) for r in rows]
    box_w = max(widths) + 70
    left = (OUT_W - box_w) / 2
    d.rounded_rectangle((left, top, left + box_w, top + box_h), radius=18, fill=(20, 14, 38, int(215 * alpha)),
                        outline=(255, 171, 90, int(255 * alpha)), width=3)
    for i, row in enumerate(rows):
        x = (OUT_W - widths[i]) / 2
        y = top + 15 + i * line_h
        d.text((x, y), row, font=font, fill=(255, 255, 255, int(255 * alpha)))
    img.alpha_composite(layer)


def draw_mark(img, rect, alpha):
    if rect is None or alpha <= 0:
        return
    x, y, w, h = rect
    pad = 8
    box = (x - pad, y - pad, x + w + pad, y + h + pad)
    # 周りを少し暗く
    shade = Image.new("L", img.size, int(110 * alpha))
    ImageDraw.Draw(shade).rounded_rectangle(box, radius=14, fill=0)
    dark = Image.new("RGBA", img.size, (10, 6, 24, 0))
    dark.putalpha(shade)
    img.alpha_composite(dark)
    # 光る枠
    glow = Image.new("RGBA", img.size, (0, 0, 0, 0))
    ImageDraw.Draw(glow).rounded_rectangle(box, radius=14, outline=ORANGE + (int(200 * alpha),), width=10)
    img.alpha_composite(glow.filter(ImageFilter.GaussianBlur(8)))
    ImageDraw.Draw(img).rounded_rectangle(box, radius=14, outline=ORANGE + (int(255 * alpha),), width=5)


def draw_outro(img, alpha, icon, title_font, small_font, lang):
    if alpha <= 0:
        return
    layer = Image.new("RGBA", img.size, (18, 12, 34, int(200 * alpha)))
    d = ImageDraw.Draw(layer)
    size = 170
    ic = icon.resize((size, size), Image.LANCZOS)
    ic.putalpha(Image.eval(ic.getchannel("A"), lambda v: int(v * alpha)))
    layer.alpha_composite(ic, ((OUT_W - size) // 2, 190))
    title = "SANA 8BIT VST v3"
    sub = "体験版 配布中" if lang == "ja" else "Free beta out now"
    if TWEET:
        sub = "無料｜VST3・AU・単体起動"
        title = "SANA 8BIT VST"
    for text, font, y, colour in ((title, title_font, 390, (255, 255, 255)), (sub, title_font, 470, ORANGE),
                                  (PAGE_URL, small_font, 570, (201, 191, 238))):
        w = d.textlength(text, font=font)
        d.text(((OUT_W - w) / 2, y), text, font=font, fill=colour + (int(255 * alpha),))
    img.alpha_composite(layer)


def main():
    directory, lang, out_mp4, font_path, icon_path = sys.argv[1:6]
    with open(os.path.join(directory, f"timeline_{lang}.json"), encoding="utf-8") as f:
        timeline = json.load(f)
    with open(os.path.join(directory, f"lines_{lang}.json"), encoding="utf-8") as f:
        lines = json.load(f)
    with open(os.path.join(directory, f"narration_{lang}.json"), encoding="utf-8") as f:
        narration = json.load(f)
    fps, total = timeline["fps"], timeline["frames"]
    src_w, src_h = timeline["width"], timeline["height"]
    events = timeline["events"]

    scenes = [(e["frame"], e["key"]) for e in events if "key" in e]
    scene_frames = [f for f, _ in scenes]

    # コマごとのカメラ（場面が変わるたびに、今の位置から次の位置へなめらかに）
    focus_targets = {e["frame"]: camera_for(e["focus"], src_w, src_h) for e in events if "focus" in e}
    cameras = []
    current = camera_for((0, 0, src_w, src_h), src_w, src_h)
    start, origin, target = 0, current, current
    for frame in range(total):
        if frame in focus_targets:
            start, origin, target = frame, current, focus_targets[frame]
        current = lerp_rect(origin, target, smooth((frame - start) / MOVE_FRAMES))
        cameras.append(current)

    # コマごとの枠（[0,0,0,0] は枠なし）
    marks = []
    mark, mark_start = None, 0
    by_frame = {}
    for e in events:
        if "mark" in e:
            by_frame[e["frame"]] = e["mark"]
    for frame in range(total):
        if frame in by_frame:
            r = by_frame[frame]
            mark = tuple(r) if r[2] > 0 and r[3] > 0 else None
            mark_start = frame
        alpha = smooth((frame - mark_start - MOVE_FRAMES * 0.6) / MARK_FADE)
        marks.append((mark, alpha))

    # 字幕: 場面の始まりから、解説の長さ + PAD（次の場面まで）
    subtitles = [None] * total
    for i, (frame, key) in enumerate(scenes):
        end = scene_frames[i + 1] if i + 1 < len(scenes) else total
        if key not in ("p1", "p2", "p3"):  # 案の名前は聴いている間ずっと出す
            end = min(end, frame + int((narration.get(key, 0) + PAD + VOICE_DELAY) * fps))
        for f in range(frame, end):
            subtitles[f] = (lines.get(key, {}).get("sub", ""), f - frame, end - f)

    hook_end = next((f for f, k in scenes if k == "presets"), 0)
    outro_start = next((f for f, k in scenes if k == "outro"), total)
    outro_card = outro_start + int((narration.get("outro", 2.0) + PAD) * fps)

    sub_font = ImageFont.truetype(font_path, 56 if TWEET else 38)
    hook_font = ImageFont.truetype(font_path, 92)
    credit_font = ImageFont.truetype(font_path, 22)
    title_font = ImageFont.truetype(font_path, 64)
    small_font = ImageFont.truetype(font_path, 34)
    icon = Image.open(icon_path).convert("RGBA")

    audio_path = os.path.join(directory, f"mix_{lang}.wav")
    mix_audio(directory, lang, scenes, lines, fps, total, audio_path)

    fd, tmp_mp4 = tempfile.mkstemp(suffix=".mp4", dir=os.path.dirname(os.path.abspath(out_mp4)))
    os.close(fd)
    ffmpeg = subprocess.Popen(
        ["ffmpeg", "-y", "-loglevel", "error", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", f"{OUT_W}x{OUT_H}",
         "-r", str(fps), "-i", "-", "-i", audio_path, "-c:v", "libx264", "-preset", "slow", "-crf", "21",
         "-pix_fmt", "yuv420p", "-c:a", "aac", "-b:a", "160k", "-shortest", "-movflags", "+faststart", tmp_mp4],
        stdin=subprocess.PIPE)
    frames_dir = os.path.join(directory, f"frames_{lang}")
    # 見直し用: 各場面の中ほどと最後のコマ（build/demo/chk_<lang>_<番号>_<場面>.png）
    for name in os.listdir(directory):
        if name.startswith(f"chk_{lang}_"):
            os.remove(os.path.join(directory, name))
    checks = {}
    for i, (frame, key) in enumerate(scenes):
        end = scene_frames[i + 1] if i + 1 < len(scenes) else total
        checks[(frame + end) // 2] = f"{i:02d}_{key}"
    checks[total - 1] = "99_end"
    for frame in range(total):
        src = Image.open(os.path.join(frames_dir, f"f{frame:05d}.png")).convert("RGBA")
        cx, cy, cw, ch = cameras[frame]
        img = src.resize((OUT_W, OUT_H), Image.LANCZOS, box=(cx, cy, cx + cw, cy + ch))
        scale = OUT_W / cw
        mark, alpha = marks[frame]
        if mark is not None:
            mx, my, mw, mh = mark
            draw_mark(img, ((mx - cx) * scale, (my - cy) * scale, mw * scale, mh * scale), alpha)
        sub = subtitles[frame]
        if sub is not None and frame < outro_card:
            text, since, left = sub
            hook = TWEET and frame < hook_end
            fade_in = 1.0 if hook else smooth(since / 6)  # 最初のコマから読めるように
            draw_subtitle(img, text, hook_font if hook else sub_font, min(fade_in, smooth(left / 6)), hook)
        draw_outro(img, smooth((frame - outro_card) / 15), icon, title_font, small_font, lang)
        if lang == "ja":
            d = ImageDraw.Draw(img)
            w = d.textlength(CREDIT, font=credit_font)
            d.text((OUT_W - w - 18, 12), CREDIT, font=credit_font, fill=(255, 255, 255, 200),
                   stroke_width=2, stroke_fill=(20, 14, 38, 200))
        if frame in checks:
            img.convert("RGB").resize((960, 620), Image.LANCZOS).save(
                os.path.join(directory, f"chk_{lang}_{checks[frame]}.png"))
            if checks[frame].endswith("_p1"):  # 案を聴いている所を表紙に
                img.convert("RGB").save(os.path.join(os.path.dirname(os.path.abspath(out_mp4)),
                                                     f"poster_{lang}.jpg"), quality=88)
        ffmpeg.stdin.write(img.convert("RGB").tobytes())
    ffmpeg.stdin.close()
    if ffmpeg.wait() != 0:
        os.remove(tmp_mp4)
        raise SystemExit("ffmpeg failed")
    os.replace(tmp_mp4, out_mp4)
    print(f"{out_mp4}: {total / fps:.1f} s")


if __name__ == "__main__":
    main()
