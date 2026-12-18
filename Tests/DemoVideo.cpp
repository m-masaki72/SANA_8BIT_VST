// 紹介動画（AI で音を作るところ）の絵と音を書き出す。SANA_DEMO_DIR を付けたときだけ動く（ふつうのテストでは何もしない）。
// 使い方は scripts/demo_video.sh（コマ PNG・音・場面の表を書き、scripts/demo/compose.py がズーム・枠・字幕・解説を付けて MP4 にする）。
//   SANA_DEMO_DIR      書き出し先（frames_<lang>/・audio_<lang>.wav・timeline_<lang>.json・answer_<lang>.json）
//   SANA_DEMO_LANG     ja / en（既定 ja）
//   SANA_DEMO_SECRET   AI サーバーへの署名の合言葉（answer_<lang>.json が無いときだけ使う。あれば AI は呼ばない）
//   SANA_DEMO_PICK     最後に選ぶ案の番号 1..3（既定 1）
// narration_<lang>.json（{場面: 秒}）があれば、各場面をその長さ以上に伸ばす（解説の声が切れないように）。
#include <JuceHeader.h>

#include <cmath>
#include <functional>
#include <map>
#include <vector>

#include "AiClient.h"
#include "EditorGUI.h"
#include "GUI/AiBar.h"
#include "GUI/Character.h"
#include "GUI/FlowMap.h"
#include "GUI/Pages.h"
#include "GUI/TileStrip.h"
#include "PluginProcessor.h"

namespace {
constexpr int FPS = 30;
constexpr double SAMPLE_RATE = 48000.0;
constexpr int SAMPLES_PER_FRAME = (int)SAMPLE_RATE / FPS;
constexpr float SCALE = 2.0f;      // 960x620 → 1920x1240
constexpr int STEP_FRAMES = 3;     // 16 分音符 = 0.1 秒（150 BPM）
constexpr double SCENE_PAD = 0.5;  // 解説が終わってから次の場面までの間

// ボス戦っぽいフレーズ（16 分音符、-1 = 休み）
const int RIFF[] = {69, 69, 72, 69, 74, 69, 76, 74, 72, 69, 67, 69, 72, -1, 76, -1,
                    77, 76, 74, 72, 74, 72, 71, 72, 69, -1, 64, -1, 69, -1, -1, -1};

template <typename T>
T* findFirstOf(Component& root) {
  for (auto* child : root.getChildren()) {
    if (auto* found = dynamic_cast<T*>(child)) {
      return found;
    }
    if (auto* found = findFirstOf<T>(*child)) {
      return found;
    }
  }
  return nullptr;
}

// 文字で探すボタン（エディターの非公開のボタン用）
TextButton* findButton(Component& root, const String& text) {
  for (auto* child : root.getChildren()) {
    if (auto* button = dynamic_cast<TextButton*>(child); button != nullptr && button->getButtonText() == text) {
      return button;
    }
    if (auto* found = findButton(*child, text)) {
      return found;
    }
  }
  return nullptr;
}

// 画面に出ていない部品はタイマーが止まる（isShowing が偽）ので、型の帯は毎コマ自分で読み直す
void pollStrips(Component& root) {
  for (auto* child : root.getChildren()) {
    if (auto* strip = dynamic_cast<sana_gui::TileStrip*>(child)) {
      strip->poll();
    }
    pollStrips(*child);
  }
}

var rectVar(Rectangle<int> r) {
  Array<var> a{r.getX(), r.getY(), r.getWidth(), r.getHeight()};
  return a;
}

// メッセージを少し回す（動画の時間は進めない）
void pump(int times) {
  for (int i = 0; i < times; ++i) {
    MessageManager::getInstance()->runDispatchLoopUntil(30);
  }
}

// Twitter 用の話の伴奏: 16 分音符 32 個（2 小節）のくり返し
constexpr int LOOP_STEPS = 32;
struct Note {
  int step, note, length;
};
struct Track {
  PluginProcessor* processor = nullptr;
  std::unique_ptr<PluginProcessor> own;  // 伴奏の楽器（主役はエディターの processor）
  std::vector<Note> notes;
  float gain = 1.0f;
  int held = -1;
  int offFrame = 0;
};

struct Recorder {
  Recorder(PluginProcessor& p, EditorGUI& e, const File& f) : processor(p), editor(e), frames(f) {}

  PluginProcessor& processor;
  EditorGUI& editor;
  File frames;
  std::map<String, double> narration;  // 場面 → 解説の秒数
  AudioBuffer<float> audio{2, 0};
  int frame = 0;
  std::vector<std::pair<int, int>> pending;  // (コマ, ノート: 正 = 押す / 負 = 離す)
  Array<var> events;                         // 場面の表（compose.py が読む）
  std::vector<Track> tracks;
  bool looping = false;
  int loopStart = 0;
  String sceneKey;
  int sceneStart = 0;

  double nowMs() const { return frame * 1000.0 / FPS; }

  // 部品の場所（書き出す絵の画素）
  Rectangle<int> rectOf(Component& c) const { return scaled(editor.getLocalArea(&c, c.getLocalBounds())); }
  Rectangle<int> rectIn(Component& c, Rectangle<int> area) const { return scaled(editor.getLocalArea(&c, area)); }
  Rectangle<int> full() const { return scaled(editor.getLocalBounds()); }
  static Rectangle<int> scaled(Rectangle<int> r) { return (r.toFloat() * SCALE).toNearestInt(); }

  // 場面を始める: focus = カメラが寄る所、mark = 枠で囲む所（空なら枠なし）
  void scene(const String& key, Rectangle<int> focus, Rectangle<int> mark = {}) {
    sceneKey = key;
    sceneStart = frame;
    auto* event = new DynamicObject();
    event->setProperty("frame", frame);
    event->setProperty("key", key);
    event->setProperty("focus", rectVar(focus));
    event->setProperty("mark", rectVar(mark));
    events.add(var(event));
  }
  // 場面の途中で枠だけ動かす
  void mark(Rectangle<int> mark) {
    auto* event = new DynamicObject();
    event->setProperty("frame", frame);
    event->setProperty("mark", rectVar(mark));
    events.add(var(event));
  }
  // 解説が言い終わるまで待つ
  void fill() {
    const auto it = narration.find(sceneKey);
    if (it != narration.end()) {
      const int end = sceneStart + (int)std::ceil((it->second + SCENE_PAD) * FPS);
      while (frame < end) {
        step();
      }
    }
  }

  void step() {
    stepLoop();
    auto& keys = processor.getKeyboardState();
    for (auto it = pending.begin(); it != pending.end();) {
      if (it->first <= frame) {
        if (it->second > 0) {
          keys.noteOn(1, it->second, 0.9f);
        } else {
          keys.noteOff(1, -it->second, 0.0f);
        }
        it = pending.erase(it);
      } else {
        ++it;
      }
    }
    AudioBuffer<float> block(2, SAMPLES_PER_FRAME);
    block.clear();
    MidiBuffer midi;
    processor.processBlock(block, midi);
    // 伴奏を足す
    for (auto& track : tracks) {
      if (track.own != nullptr) {
        AudioBuffer<float> part(2, SAMPLES_PER_FRAME);
        part.clear();
        MidiBuffer none;
        track.own->processBlock(part, none);
        for (int ch = 0; ch < 2; ++ch) {
          block.addFrom(ch, 0, part, ch, 0, SAMPLES_PER_FRAME, track.gain);
        }
      }
    }
    const int at = audio.getNumSamples();
    audio.setSize(2, at + SAMPLES_PER_FRAME, true, true, true);
    for (int ch = 0; ch < 2; ++ch) {
      audio.copyFrom(ch, at, block, ch, 0, SAMPLES_PER_FRAME);
    }
    // 画面の更新（タイマーで動く部品）を回してから撮る
    MessageManager::getInstance()->runDispatchLoopUntil(40);
    pollStrips(editor);
    const auto img = editor.createComponentSnapshot(editor.getLocalBounds(), true, SCALE);
    const auto file = frames.getChildFile(String::formatted("f%05d.png", frame));
    file.deleteFile();
    FileOutputStream out(file);
    PNGImageFormat().writeImageToStream(img, out);
    ++frame;
  }

  // ループの今の位置を鳴らす
  void stepLoop() {
    const int pos = (frame - loopStart) % (LOOP_STEPS * STEP_FRAMES);
    for (auto& track : tracks) {
      auto& keys = track.processor->getKeyboardState();
      if (track.held >= 0 && (!looping || frame >= track.offFrame)) {
        keys.noteOff(1, track.held, 0.0f);
        track.held = -1;
      }
      if (!looping || pos % STEP_FRAMES != 0) {
        continue;
      }
      for (const auto& n : track.notes) {
        if (n.step == pos / STEP_FRAMES) {
          keys.noteOn(1, n.note, 0.9f);
          track.held = n.note;
          track.offFrame = frame + n.length * STEP_FRAMES - 1;
        }
      }
    }
  }
  void startLoop() {
    looping = true;
    loopStart = frame;
  }
  void stopLoop() { looping = false; }
  // ループの頭まで進める
  void alignLoop() {
    while ((frame - loopStart) % (LOOP_STEPS * STEP_FRAMES) != 0) {
      step();
    }
  }

  void wait(double seconds) {
    for (int i = 0, n = (int)(seconds * FPS); i < n; ++i) {
      step();
    }
  }

  // フレーズを 1 回弾き、余韻を tail 秒待つ
  void play(double tail = 0.8) {
    const int start = frame;
    int i = 0;
    for (const int note : RIFF) {
      if (note > 0) {
        pending.push_back({start + i * STEP_FRAMES, note});
        pending.push_back({start + i * STEP_FRAMES + STEP_FRAMES - 1, -note});
      }
      ++i;
    }
    wait((double)(i * STEP_FRAMES) / FPS + tail);
  }

  void type(TextEditor& input, const String& text) {
    for (int i = 1; i <= text.length(); ++i) {
      input.setText(text.substring(0, i), false);
      input.moveCaretToEnd();
      step();
      step();
    }
    wait(0.6);
  }
};
// ファクトリープリセットを名前で読む
bool loadByName(PluginProcessor& p, const String& name) {
  for (int i = 0; i < p.getNumPrograms(); ++i) {
    if (p.getProgramName(i) == name) {
      p.setCurrentProgram(i);
      return true;
    }
  }
  return false;
}

// Twitter 用の話（約 35 秒）: 曲づくりの途中で音作りに困る → ことばで頼む → 曲に混ぜたまま聴き比べ
void tweetStory(UnitTest& test, Recorder& rec, EditorGUI& editor, sana_gui::AiBar& bar, WaitableEvent& release) {
  auto& processor = rec.processor;
  const auto addBacking = [&](const String& preset, std::vector<Note> notes, float gain) {
    Track t;
    t.own = std::make_unique<PluginProcessor>();
    t.processor = t.own.get();
    t.own->setPlayConfigDetails(0, 2, SAMPLE_RATE, SAMPLES_PER_FRAME);
    t.own->prepareToPlay(SAMPLE_RATE, SAMPLES_PER_FRAME);
    test.expect(loadByName(*t.own, preset), preset);
    t.notes = std::move(notes);
    t.gain = gain;
    rec.tracks.push_back(std::move(t));
  };
  std::vector<Note> kick, snare, hat, bass;
  for (int s = 0; s < LOOP_STEPS; s += 2) {
    hat.push_back({s, 72, 1});
    bass.push_back({s, s < 16 ? 45 : 41, 1});  // Am → F
  }
  for (int s = 0; s < LOOP_STEPS; s += 8) {
    kick.push_back({s, 48, 2});
    snare.push_back({s + 4, 60, 2});
  }
  addBacking("Punch Kick", kick, 0.8f);
  addBacking("Tight Snare", snare, 0.55f);
  addBacking("Noise Hihat", hat, 0.3f);
  addBacking("Pluck Bass", bass, 0.6f);
  Track lead;
  lead.processor = &processor;
  lead.notes = {{0, 76, 6}, {6, 74, 2}, {8, 72, 4}, {12, 71, 4}, {16, 72, 6}, {22, 69, 2}, {24, 76, 4}, {28, 79, 4}};
  rec.tracks.push_back(std::move(lead));

  auto& input = bar.instructionEditor();
  const auto chat = rec.rectOf(bar);

  // 1. 素の四角い波がループに乗っている
  editor.showScreen(sana_gui::Screen::Wave);
  rec.startLoop();
  rec.scene("hook", rec.full());
  rec.wait(3.2);
  rec.fill();

  // 2. プリセットを送り続ける
  rec.scene("presets", rec.full());
  for (const auto* name : {"Voice Lead", "Saw Screamer", "Lo-Fi Lead", "Trill Lead", "Sine Whistle", "Riser Lead"}) {
    test.expect(loadByName(processor, name), name);
    rec.wait(0.8);
  }
  rec.fill();
  processor.setCurrentProgram(0);

  // 3. どこを触ればいいのか
  rec.scene("knobs", rec.full());
  for (const auto screen : {sana_gui::Screen::Layer, sana_gui::Screen::Effects, sana_gui::Screen::Settings,
                            sana_gui::Screen::Effects, sana_gui::Screen::Layer}) {
    editor.showScreen(screen);
    rec.wait(0.7);
  }
  rec.fill();

  // 4. 音を止めて、ことばで頼む
  rec.stopLoop();
  editor.showScreen(sana_gui::Screen::Wave);
  rec.scene("ask", chat, rec.rectOf(input));
  rec.wait(0.5);
  rec.type(input, String::fromUTF8("主役になる、切ないリード"));
  test.expect(bar.send(input.getText()));
  rec.fill();
  rec.wait(0.8);
  release.signal();
  test.expect(bar.client().waitForResult(AiClient::TIMEOUT_MS + 5000), "no answer from the AI server");
  pump(20);
  bar.pollClient();
  test.expect(bar.session().size() > 0, bar.statusText());

  // 5. 同じループのまま順に聴き比べる
  auto& lines = bar.proposalLines();
  rec.startLoop();
  rec.scene("proposals", chat, rec.rectOf(lines));
  rec.fill();
  rec.alignLoop();
  for (int i = 0; i < bar.session().size(); ++i) {
    bar.select(i);
    rec.scene("p" + String(i + 1), rec.full(), rec.rectIn(lines, lines.proposalBounds(i)));
    rec.wait(3.2);
  }

  // 6. 決めて、自分の手で仕上げる
  bar.select(0);
  rec.scene("apply", rec.full(), rec.rectOf(bar.applyButton()));
  rec.wait(1.0);
  bar.applySelected();
  rec.mark({});
  editor.showScreen(sana_gui::Screen::Effects);
  pump(5);
  if (auto* effects = findFirstOf<sana_gui::EffectsPage>(editor)) {
    effects->selectBox(sana_gui::Box::Reverb);
    rec.mark(rec.rectOf(*effects));
  }
  for (auto* param : processor.getParameters()) {
    auto* ranged = dynamic_cast<RangedAudioParameter*>(param);
    if (ranged != nullptr && ranged->getParameterID() == "REVERB_MIX") {
      const float from = ranged->getValue();
      for (int i = 1; i <= 30; ++i) {
        ranged->setValueNotifyingHost(jlimit(0.0f, 1.0f, from + 0.35f * (float)i / 30.0f));
        rec.step();
      }
    }
  }
  if (auto* undo = findButton(editor, sana_gui::L("戻す", "Undo"))) {
    rec.mark(rec.rectOf(*undo));
  }
  rec.wait(1.0);
  rec.fill();

  // 7. 締め
  editor.showScreen(sana_gui::Screen::Wave);
  rec.alignLoop();
  rec.scene("outro", rec.full());
  rec.wait(3.2);
  rec.fill();
  rec.stopLoop();
  rec.wait(1.0);
}
}  // namespace

class DemoVideo : public UnitTest {
 public:
  DemoVideo() : UnitTest("Demo video", "Demo") {}

  void runTest() override {
    const auto dirName = SystemStats::getEnvironmentVariable("SANA_DEMO_DIR", {});
    if (dirName.isEmpty()) {
      return;
    }
    beginTest("Render the AI demo");
    const File dir(dirName);
    const auto lang = SystemStats::getEnvironmentVariable("SANA_DEMO_LANG", "ja");
    const bool ja = lang == "ja";
    const int pick = jlimit(1, 3, SystemStats::getEnvironmentVariable("SANA_DEMO_PICK", "1").getIntValue()) - 1;
    const auto frames = dir.getChildFile("frames_" + lang);
    frames.deleteRecursively();
    frames.createDirectory();
    const auto cache = dir.getChildFile("answer_" + lang + ".json");
    sana_gui::forceJapanese(ja ? 1 : 0);

    PluginProcessor processor;
    processor.setPlayConfigDetails(0, 2, SAMPLE_RATE, SAMPLES_PER_FRAME);
    processor.prepareToPlay(SAMPLE_RATE, SAMPLES_PER_FRAME);
    const auto settings = File::getSpecialLocation(File::tempDirectory)
                              .getChildFile("sana_demo_" + String::toHexString(Random::getSystemRandom().nextInt()) + ".xml");
    {
      EditorGUI editor(processor, settings);
      Recorder rec(processor, editor, frames);
      const auto narration = JSON::parse(dir.getChildFile("narration_" + lang + ".json"));
      if (auto* object = narration.getDynamicObject()) {
        for (const auto& property : object->getProperties()) {
          rec.narration[property.name.toString()] = (double)property.value;
        }
      }
      auto* bar = findFirstOf<sana_gui::AiBar>(editor);
      auto* character = findFirstOf<sana_gui::CharacterView>(editor);
      auto* flow = findFirstOf<sana_gui::FlowMap>(editor);
      expect(bar != nullptr && character != nullptr && flow != nullptr);
      if (bar == nullptr || character == nullptr || flow == nullptr) {
        return;
      }
      auto& input = bar->instructionEditor();
      character->setClock([&rec] { return rec.nowMs(); });
      bar->setInstallIdFile(dir.getChildFile("demo_install_id"));

      // AI: 答えは保存したものを使う。無ければ本物のサーバーに 1 回だけ聞いて保存する。
      // 動画の中の「考え中」の長さはこちらで決める（release を合図に答えを渡す）
      WaitableEvent release;
      const auto secret = SystemStats::getEnvironmentVariable("SANA_DEMO_SECRET", {});
      auto transport = [&release, cache](const String& url, const String& body, const String& headers) {
        AiClient::Response response;
        if (cache.existsAsFile()) {
          response = {200, cache.loadFileAsString()};
        } else {
          WebInputStream stream(URL(url).withPOSTData(body), true);
          stream.withExtraHeaders(headers).withConnectionTimeout(AiClient::TIMEOUT_MS).withNumRedirectsToFollow(0);
          if (stream.connect(nullptr)) {
            response = {stream.getStatusCode(), stream.readEntireStreamAsString()};
          }
          if (response.status == 200) {
            TemporaryFile temp(cache);
            temp.getFile().replaceWithText(response.body);
            temp.overwriteTargetFileWithTemporary();
          }
        }
        release.wait(-1);
        return response;
      };
      bar->setClient(std::make_unique<AiClient>(String(AiClient::ENDPOINT), transport, secret));

      const auto instruction = ja ? String::fromUTF8("ボス戦の熱いリードにして！エコーも少し") : String("A hot lead for a boss battle, with a little echo");
      const auto question = ja ? String::fromUTF8("エコーはどこ？") : String("Where is the echo?");
      const auto chat = rec.rectOf(*bar);

      if (SystemStats::getEnvironmentVariable("SANA_DEMO_STORY", {}) == "tweet") {
        tweetStory(*this, rec, editor, *bar, release);
      } else {
      // 1. 素の音
      editor.showScreen(sana_gui::Screen::Wave);
      rec.scene("intro", rec.full());
      rec.wait(0.8);
      rec.play();
      rec.fill();

      // 2. 頼みごとを打って送る
      rec.scene("ask", chat, rec.rectOf(input));
      rec.wait(0.3);
      rec.type(input, instruction);
      expect(bar->send(input.getText()));
      rec.fill();

      // 3. 考え中（解説が終わるまで答えを渡さない）
      rec.scene("think", chat, rec.rectOf(*character));
      rec.wait(1.5);
      rec.fill();
      release.signal();
      expect(bar->client().waitForResult(AiClient::TIMEOUT_MS + 5000), "no answer from the AI server");
      pump(20);
      bar->pollClient();
      expect(bar->session().size() > 0, bar->statusText());

      // 4. 案が届く
      auto& lines = bar->proposalLines();
      rec.scene("proposals", chat, rec.rectOf(lines));
      rec.wait(1.0);
      rec.fill();

      // 5. 順に聴き比べる（選んだ行を囲む）。名前を言い終えてから、声と重ねずに 2 回じっくり聴かせる。
      //    画面全体を映して、案で波形のバーが変わるところも見せる
      for (int i = 0; i < bar->session().size(); ++i) {
        bar->select(i);
        rec.scene("p" + String(i + 1), rec.full(), rec.rectIn(lines, lines.proposalBounds(i)));
        rec.fill();
        rec.play(0.2);
        rec.play(0.8);
      }

      // 6. 決める
      bar->select(jmin(pick, bar->session().size() - 1));
      // 決定してから、左上の「戻す」を囲む（決定したボタンは消えるので全体を映す）
      rec.scene("apply", rec.full(), rec.rectOf(bar->applyButton()));
      rec.wait(1.8);
      bar->applySelected();
      if (auto* undo = findButton(editor, sana_gui::L("戻す", "Undo"))) {
        rec.mark(rec.rectOf(*undo));
      }
      rec.wait(0.8);
      rec.fill();

      // 7. エフェクトの画面で弾く
      editor.showScreen(sana_gui::Screen::Effects);
      pump(5);
      auto* effects = findFirstOf<sana_gui::EffectsPage>(editor);
      const auto page = effects != nullptr ? rec.rectOf(*effects) : rec.full();
      rec.scene("effects", page.getUnion(rec.rectOf(*flow)), page);
      rec.wait(0.4);
      rec.play(0.6);
      rec.fill();

      // 8. 場所を聞く → 案内してもらう
      editor.showScreen(sana_gui::Screen::Wave);
      rec.scene("where", chat, rec.rectOf(input));
      rec.wait(0.3);
      rec.type(input, question);
      expect(bar->send(input.getText()));
      input.clear();
      rec.wait(0.8);
      rec.mark(rec.rectOf(bar->showPlaceButton()));
      rec.fill();
      rec.scene("showme", rec.full(), rec.rectOf(bar->showPlaceButton()));
      rec.wait(0.8);
      if (bar->showPlaceButton().onClick) {
        bar->showPlaceButton().onClick();
      }
      pump(5);
      if (auto* shown = findFirstOf<sana_gui::EffectsPage>(editor)) {
        rec.mark(rec.rectOf(*shown));
      }
      rec.wait(1.0);
      rec.fill();

      // 9. 締め
      rec.scene("outro", rec.full());
      rec.play(1.2);
      rec.fill();
      rec.wait(1.0);
      }

      // 音と場面の表を書く
      const auto wav = dir.getChildFile("audio_" + lang + ".wav");
      wav.deleteFile();
      std::unique_ptr<OutputStream> out = wav.createOutputStream();
      WavAudioFormat format;
      const auto options = AudioFormatWriterOptions{}.withSampleRate(SAMPLE_RATE).withNumChannels(2).withBitsPerSample(16);
      if (auto writer = format.createWriterFor(out, options)) {
        writer->writeFromAudioSampleBuffer(rec.audio, 0, rec.audio.getNumSamples());
      }
      auto* timeline = new DynamicObject();
      timeline->setProperty("fps", FPS);
      timeline->setProperty("frames", rec.frame);
      timeline->setProperty("width", rec.full().getWidth());
      timeline->setProperty("height", rec.full().getHeight());
      Array<var> names;
      for (int i = 0; i < bar->session().size(); ++i) {
        names.add(bar->session().proposal(i).result.name);
      }
      timeline->setProperty("proposals", names);
      timeline->setProperty("events", rec.events);
      const auto timelineFile = dir.getChildFile("timeline_" + lang + ".json");
      TemporaryFile temp(timelineFile);
      temp.getFile().replaceWithText(JSON::toString(var(timeline)));
      temp.overwriteTargetFileWithTemporary();
      logMessage("demo frames: " + String(rec.frame));
    }
    settings.deleteFile();
    processor.releaseResources();
    sana_gui::forceJapanese(0);
  }
};

static DemoVideo demoVideo;
