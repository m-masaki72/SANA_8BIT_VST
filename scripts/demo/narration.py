"""紹介動画の解説（字幕と声）を作る。

日本語は VOICEVOX（四国めたん・ノーマル）で声を作り、英語は字幕だけ（長さは文字数から決める）。
使い方: python scripts/demo/narration.py <build/demo> <ja|en>
書くもの:
  narration_<lang>.json  {場面: 秒}（Tests/DemoVideo.cpp が場面をこの長さ以上にする）
  lines_<lang>.json      {場面: {"sub": 字幕, "wav": 声のファイル or null}}（compose.py が使う）
  voice/<hash>.wav       声（文が同じなら作り直さない）
VOICEVOX のエンジン（http://127.0.0.1:50021）が動いていること。クレジット: VOICEVOX:四国めたん
"""

import hashlib
import json
import os
import sys
import tempfile
import urllib.parse
import urllib.request
import wave

ENGINE = "http://127.0.0.1:50021"
SPEAKER = 2  # 四国めたん ノーマル
SPEED = 1.12
NUMBERS_JA = ["一つ目", "二つ目", "三つ目"]

# (場面, 字幕, 読み)。読みが None なら字幕をそのまま読む
JA = [
    ("intro", "SANA 8BIT VST は、レトロゲームのようなピコピコ音を作れる無料のシンセですわ。まずは素の四角い波から。",
     "サナ エイトビット ブイエスティーは、レトロゲームのような、ピコピコ音を作れる、無料のシンセですわ。まずは、素の四角い波から。"),
    ("ask", "右にいる SANA に、作りたい音をことばで頼めますの。", "右にいるサナに、作りたい音を、ことばで頼めますの。"),
    ("think", "SANA が今の音を見ながら、案を考えてくれますわ。", "サナが今の音を見ながら、案を考えてくれますわ。"),
    ("proposals", "案が 3 つ届きましたわ。小さなグラフが、それぞれ変わる場所ですの。",
     "案が三つ届きましたわ。小さなグラフが、それぞれ変わる場所ですの。"),
    ("p1", None, None),
    ("p2", None, None),
    ("p3", None, None),
    ("apply", "気に入った案は「これにする」で決定。左上の「戻す」で、いつでも元の音に戻せますわ。",
     "気に入った案は、これにする、で決定。左上の、戻す、で、いつでも元の音に戻せますわ。"),
    ("effects", "決めた音は、いつものつまみでそのまま細かく直せますの。", None),
    ("where", "つまみの場所がわからなければ、SANA に聞いてみましょう。", "つまみの場所がわからなければ、サナに聞いてみましょう。"),
    ("showme", "「画面を出す」を押すと、その場所まで案内してくれますわ。", "画面を出す、を押すと、その場所まで案内してくれますわ。"),
    ("outro", "SANA 8BIT VST、ただいま体験版を無料配布中ですわ。ぜひ遊んでくださいまし！",
     "サナ エイトビット ブイエスティー、ただいま体験版を、無料配布中ですわ。ぜひ遊んでくださいまし！"),
]

EN = [
    ("intro", "SANA 8BIT VST is a free synth for retro game sounds. First, the plain square wave."),
    ("ask", "Ask SANA on the right for the sound you want, in your own words."),
    ("think", "SANA looks at the current sound and thinks up proposals."),
    ("proposals", "Three proposals arrive. The small graphs show what each one changes."),
    ("p1", None),
    ("p2", None),
    ("p3", None),
    ("apply", "Apply the one you like. Undo always takes you back."),
    ("effects", "The result is plain knobs you can keep tweaking."),
    ("where", "Lost? Ask SANA where something is."),
    ("showme", "Show me takes you right there."),
    ("outro", "SANA 8BIT VST: the free beta is out now!"),
]


def write_atomic(path, data):
    fd, tmp = tempfile.mkstemp(dir=os.path.dirname(path))
    with os.fdopen(fd, "wb") as f:
        f.write(data)
    os.replace(tmp, path)


def post(path, params, body=None):
    url = ENGINE + path + "?" + urllib.parse.urlencode(params)
    data = json.dumps(body).encode("utf-8") if body is not None else b""
    request = urllib.request.Request(url, data=data, method="POST", headers={"Content-Type": "application/json"})
    with urllib.request.urlopen(request, timeout=60) as response:
        return response.read()


def synthesize(text, voice_dir):
    key = hashlib.sha1(f"{SPEAKER}|{SPEED}|{text}".encode("utf-8")).hexdigest()[:16]
    path = os.path.join(voice_dir, key + ".wav")
    if not os.path.exists(path):
        query = json.loads(post("/audio_query", {"text": text, "speaker": SPEAKER}))
        query["speedScale"] = SPEED
        query["outputSamplingRate"] = 48000
        query["outputStereo"] = False
        query["prePhonemeLength"] = 0.05
        query["postPhonemeLength"] = 0.1
        write_atomic(path, post("/synthesis", {"speaker": SPEAKER}, query))
    with wave.open(path, "rb") as w:
        seconds = w.getnframes() / w.getframerate()
    return path, seconds


def proposal_names(directory, lang):
    try:
        with open(os.path.join(directory, f"answer_{lang}.json"), encoding="utf-8") as f:
            return [p.get("name", "") for p in json.load(f)["proposals"]]
    except (OSError, ValueError, KeyError):
        return []


def main():
    directory, lang = sys.argv[1], sys.argv[2]
    names = proposal_names(directory, lang)
    voice_dir = os.path.join(directory, "voice")
    os.makedirs(voice_dir, exist_ok=True)
    seconds, lines = {}, {}
    if lang == "ja":
        for key, sub, say in JA:
            if key in ("p1", "p2", "p3"):
                i = int(key[1:]) - 1
                name = names[i] if i < len(names) else ""
                sub = f"{NUMBERS_JA[i]}は「{name}」。" if name else f"{NUMBERS_JA[i]}の案。"
                say = f"{NUMBERS_JA[i]}は、{name}。" if name else None
            wav, length = synthesize(say or sub, voice_dir)
            seconds[key] = round(length, 3)
            lines[key] = {"sub": sub, "wav": wav}
    else:
        for key, sub in EN:
            if key in ("p1", "p2", "p3"):
                i = int(key[1:]) - 1
                name = names[i] if i < len(names) else ""
                sub = f"Proposal {i + 1}: {name}" if name else f"Proposal {i + 1}"
            # 読む速さ: 1 秒に 2.7 語、最低 2 秒
            seconds[key] = round(max(2.0, len(sub.split()) / 2.7), 3)
            lines[key] = {"sub": sub, "wav": None}
    write_atomic(os.path.join(directory, f"narration_{lang}.json"), json.dumps(seconds, ensure_ascii=False, indent=1).encode("utf-8"))
    write_atomic(os.path.join(directory, f"lines_{lang}.json"), json.dumps(lines, ensure_ascii=False, indent=1).encode("utf-8"))
    print(f"narration {lang}: {sum(seconds.values()):.1f} s in {len(seconds)} scenes")


if __name__ == "__main__":
    main()
