#include "Help.h"

#include <vector>

namespace sana_gui::Help {

namespace {
struct Topic {
  const char* key;
  std::vector<const char*> words;  // 小文字で比べる
  bool always;                     // 質問らしくなくても答える（AI では変えない設定）
  const char* ja;
  const char* en;
  Screen screen;
  Box box;
};

const std::vector<Topic>& table() {
  static const std::vector<Topic> topics{
      {"portamento",
       {"ポルタメント", "porta", "glide", "グライド", "すべらせ", "滑らせ", "スライド", "slide"},
       true,
       "ポルタメントは、音から次の音へ高さをすべらせる機能ですわ。「詳しい設定」の「鳴らし方」を PORTAMENTO にして、"
       "「ポルタメント」で すべる時間を決めますの。AI の音作りでは変えませんので、ここで設定してくださいまし。",
       "Portamento glides the pitch from one note to the next. In Settings, set Voicing to PORTAMENTO and choose the "
       "glide time. AI proposals never change it.",
       Screen::Settings, Box::Mixer},
      {"voicing",
       {"鳴らし方", "モノ", "ポリ", "mono", "poly", "voicing"},
       true,
       "「鳴らし方」は、和音で鳴らす（POLY）か、1 音ずつ鳴らす（MONO）か、すべらせる（PORTAMENTO）かですわ。"
       "「詳しい設定」にありますの。",
       "Voicing chooses chords (POLY), one note at a time (MONO) or gliding notes (PORTAMENTO). It is in Settings.",
       Screen::Settings, Box::Mixer},
      {"tuning",
       {"チューニング", "基準", "440", "tune", "tuning", "a4"},
       true,
       "チューニング（A の音の高さ、ふつうは 440 Hz）は「詳しい設定」の「チューニング」で変えられますわ。",
       "Tuning (the pitch of A, usually 440 Hz) is in Settings.",
       Screen::Settings, Box::Count},
      {"bend",
       {"ベンド", "bend", "ピッチホイール", "pitch wheel"},
       true,
       "ピッチベンドで動く幅（半音いくつ分か）は「詳しい設定」の「ベンド幅」ですわ。",
       "How far the pitch bend wheel moves the pitch (in semitones) is Bend range in Settings.",
       Screen::Settings, Box::Count},
      {"velocity",
       {"ベロシティ", "velocity", "強さ", "タッチ"},
       false,
       "鍵盤を弾く強さで音量を変えるかは「詳しい設定」の「強さで音量」ですわ。レイヤーごとに決められますの。",
       "How much playing harder makes it louder is Velocity in Settings, per layer.",
       Screen::Settings, Box::Count},
      {"speed",
       {"速さ", "速く", "遅く", "スピード", "speed", "テンポ", "tempo"},
       false,
       "ステップの進む速さは「波形をつくる」の上の「速さ」で、行（音量・音程・形・アルペジオ）ごとに決めますわ。1 秒に何歩 進むかで出ますの。全部まとめて速くするなら「詳しい設定」の「全体の速さ」ですの。",
       "How fast the steps move is Speed at the top of the Wave screen, set per row in steps per second. Step speed in Settings scales every row at once.",
       Screen::Wave, Box::Count},
      {"loop",
       {"くり返", "繰り返", "ループ", "loop", "repeat", "1回だけ", "一回だけ"},
       false,
       "行ごとに「くり返す」か「1 回だけ」かを選べますわ。「波形をつくる」で行を選んで、右上で切り替えますの。",
       "Each row can repeat or play once. Pick the row on the Wave screen and switch it at the top right.",
       Screen::Wave, Box::Count},
      {"steps",
       {"ステップ数", "ステップ", "step", "長さ", "length"},
       false,
       "「波形をつくる」の上の「ステップ」で、見ている行を 4・8・16・32 歩にできますわ。行ごとに別々で、速さはその隣ですの。",
       "Steps (4, 8, 16 or 32) is at the top of the Wave screen, per row, next to the speed.",
       Screen::Wave, Box::Count},
      {"arpeggio",
       {"アルペジオ", "arp"},
       false,
       "アルペジオは「波形をつくる」の「アルペジオ」の行ですわ。型（メジャー・マイナー・オクターブ）から選べますの。",
       "The arpeggio is the Arpeggio row on the Wave screen. Start from a pattern (major, minor, octave).",
       Screen::Wave, Box::Count},
      {"wave",
       {"波形", "矩形", "三角", "ノコギリ", "ノイズ", "wave", "square", "triangle", "saw", "noise"},
       false,
       "音の形は「波形をつくる」の「形」の行ですわ。下の型を押すと全部がその形に、マスを押すとそこだけ変わりますの。",
       "The sound's shape is the Shape row on the Wave screen. A tile below sets every step; clicking a step paints "
       "just that one.",
       Screen::Wave, Box::Count},
      {"release",
       {"余韻", "リリース", "release", "離した", "離すと", "tail"},
       false,
       "鍵盤を離した後の余韻は「波形をつくる」の画面で音量の行を開くと右下にある「余韻 ◂ ▸」で伸ばせますわ。音量の行の下の番号を押すと、離した後に進む位置も決められますの。",
       "The tail after you let go is the Release ◂ ▸ at the bottom right of the Volume row on the Wave screen. Click a step number "
       "under the Volume row to choose where it goes on release.",
       Screen::Wave, Box::Count},
      {"vibrato",
       {"ビブラート", "vibrato", "揺ら", "ゆら"},
       false,
       "ビブラート（音の高さの揺れ）は「レイヤー」の画面で、レイヤーごとに決めますわ。",
       "Vibrato is on the Layers screen, per layer.",
       Screen::Layer, Box::Count},
      {"brightness",
       {"明るさ", "明るく", "暗く", "こもら", "フィルター", "フィルタ", "filter", "cutoff", "カットオフ", "brightness",
        "レゾナンス", "resonance"},
       false,
       "音の明るさ（フィルター）は「レイヤー」の画面の「明るさ」ですわ。フィルターの種類とレゾナンスも そこにありますの。",
       "Brightness (the filter) is on the Layers screen, with the filter type and resonance.",
       Screen::Layer, Box::Count},
      {"layers",
       {"レイヤー", "layer", "デチューン", "detune", "パン", "pan", "重ね", "左右", "厚く", "オクターブ上"},
       false,
       "2 つの音（L1・L2）の音量・左右・ずらし方は「レイヤー」の画面ですわ。L2 をオンにすると重なりますの。",
       "Level, pan and detune of the two layers (L1, L2) are on the Layers screen. Turn L2 on to stack them.",
       Screen::Layer, Box::Mixer},
      {"circuit",
       {"回路", "circuit", "ビット", "bit", "歪", "drive", "ドライブ", "ファミコン", "ゲームボーイ", "chip"},
       false,
       "昔のゲーム機らしい ざらつき・歪みは「エフェクト」の「回路」ですわ。型を押すだけで雰囲気が変わりますの。",
       "Old console grit and drive is Circuit on the Effects screen. Try its types.",
       Screen::Effects, Box::Circuit},
      {"chorus",
       {"コーラス", "chorus", "広が"},
       false,
       "音の広がり・うねりは「エフェクト」の「コーラス」ですわ。",
       "Width and shimmer is Chorus on the Effects screen.",
       Screen::Effects, Box::Chorus},
      {"echo",
       {"エコー", "echo", "ディレイ", "delay", "やまびこ"},
       false,
       "音のくり返し（やまびこ）は「エフェクト」の「エコー」ですわ。",
       "Repeats are Echo on the Effects screen.",
       Screen::Effects, Box::Echo},
      {"reverb",
       {"リバーブ", "reverb", "響き", "残響", "ホール", "hall"},
       false,
       "部屋の響きは「エフェクト」の「リバーブ」ですわ。",
       "Room sound is Reverb on the Effects screen.",
       Screen::Effects, Box::Reverb},
      {"master",
       {"全体の音量", "マスター", "master", "出口", "音が大き", "音が小さ", "うるさ", "ハイカット", "ローカット"},
       false,
       "全体の音量と、最後の高音・低音のカットは「エフェクト」の「出口」ですわ。",
       "The overall volume and the final hi/low cut are Out on the Effects screen.",
       Screen::Effects, Box::Out},
      {"ai",
       {"プロンプト", "prompt", "json", "貼り付け", "paste", "chatgpt", "チャットgpt"},
       false,
       "ほかの AI チャットで作るなら、≡ の「AI に渡す文をコピー」を貼り付けて、答えの JSON を ≡ の「AI の答え（JSON）を貼る」で読みますの。",
       "To use another AI chat: Copy prompt from the ≡ menu, paste it there, then Paste JSON from the same menu.",
       Screen::Count, Box::Count},
      {"undo",
       {"元に戻", "もとに戻", "取り消", "undo", "やり直"},
       false,
       "上の「戻す」で 1 つ前に戻れますわ。AI の案を聴いている間に押すと、聴く前の音に戻りますの。",
       "Undo at the top takes one step back. While listening to AI proposals it returns to the sound "
       "before them.",
       Screen::Count, Box::Count},
  };
  return topics;
}

// これがあれば質問（「〜はどこ？」「〜とは」）
const char* const STRONG_QUESTION_MARKS[] = {"どこ",   "とは",   "って何", "ってなに", "教えて", "使い方",  "わから",
                                             "わかん", "ヘルプ", "help",   "where",    "what is", "how do", "how to"};
// これだけなら、音を変えるお願い（「もっと明るくできる？」）でなければ質問
const char* const WEAK_QUESTION_MARKS[] = {"？", "?", "何", "なに", "どう", "how", "what"};
// 音を変えるお願いの言葉（AI に回す）
const char* const REQUEST_MARKS[] = {"もっと", "して", "ぽく", "っぽ", "たい", "にする", "make", "more", "add", "less"};


template <size_t N>
bool containsAny(const String& lower, const char* const (&marks)[N]) {
  for (const auto* mark : marks) {
    if (lower.contains(String::fromUTF8(mark))) {
      return true;
    }
  }
  return false;
}

bool looksLikeRequest(const String& lower) { return containsAny(lower, REQUEST_MARKS); }
}  // namespace

bool looksLikeQuestion(const String& text) {
  const auto lower = text.toLowerCase();
  if (containsAny(lower, STRONG_QUESTION_MARKS)) {
    return true;
  }
  return containsAny(lower, WEAK_QUESTION_MARKS) && !looksLikeRequest(lower);
}

std::optional<Answer> answer(const String& text) {
  const auto lower = text.trim().toLowerCase();
  if (lower.isEmpty()) {
    return std::nullopt;
  }
  const bool question = looksLikeQuestion(lower);
  // 質問でなければ、言葉だけで答える話題（鳴らし方など）でも、音を変えるお願いなら AI に回す
  const bool request = !question && looksLikeRequest(lower);
  for (const auto& topic : table()) {
    if (!question && (!topic.always || request)) {
      continue;
    }
    for (const auto* word : topic.words) {
      if (lower.contains(String::fromUTF8(word))) {
        Answer a;
        a.topic = topic.key;
        a.text = L(topic.ja, topic.en);
        a.screen = topic.screen;
        a.box = topic.box;
        return a;
      }
    }
  }
  if (question && (lower.contains("help") || lower.contains(String::fromUTF8("ヘルプ")) ||
                   lower.contains(String::fromUTF8("使い方")))) {
    Answer a;
    a.topic = "general";
    a.text = L("上のタブで画面を選んで、つまみや型で音を作りますの。わたくしに「もっと明るく」のように頼むと、案を 3 つ出しますわ。"
               "「ポルタメントはどこ？」のように聞けば、その画面をお見せしますの。",
               "Pick a screen with the tabs and shape the sound with the tiles and knobs. Ask me for a change (\"brighter\") "
               "and I'll make 3 proposals; ask \"where is portamento?\" and I'll show you the screen.");
    return a;
  }
  return std::nullopt;
}

StringArray topics() {
  StringArray keys;
  for (const auto& topic : table()) {
    keys.add(topic.key);
  }
  return keys;
}

}  // namespace sana_gui::Help
