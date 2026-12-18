// AI キャラクター（§3.2、ステップ 8a）: 演奏の様子（PlayMonitor）・和音の判定・セリフの間隔と出来事・
// セリフの JSON・絵・画面の設定（切ると止まる）・AI バーからの出来事。ステップ 8b: ピコピコ声（Standalone だけ）
#include <JuceHeader.h>

#include "AiClient.h"
#include "BinaryData.h"
#include "EditorGUI.h"
#include "GUI/AiBar.h"
#include "GUI/Character.h"
#include "PluginProcessor.h"
#include "TestHelpers.h"

using sana_gui::CharacterBrain;
using sana_gui::CharacterLines;
using sana_gui::CharacterView;
using sana_gui::Pose;

namespace {
String builtInJson() { return String::fromUTF8(BinaryData::lines_json, BinaryData::lines_jsonSize); }

// アプリのアイコン（Resources/icon/sana_icon.png, CMake の ICON_BIG）: ふだんの絵（Idle）を
// 紫の筐体・緑の画面の決まった色で 1024 px に描き、下に矩形波を添える。テーマには従わない
Image drawAppIcon() {
  constexpr int SIZE = 1024;
  constexpr int PIXEL = 40;
  constexpr int TOP_ROW = 4;  // 肩のボタンから
  constexpr int ROWS = 12;    // 筐体の下の縁まで
  Image image(Image::ARGB, SIZE, SIZE, true);
  Graphics g(image);

  const auto plate = Rectangle<float>(0.0f, 0.0f, (float)SIZE, (float)SIZE).reduced(8.0f);
  g.setColour(Colour(0xff1a1530));
  g.fillRoundedRectangle(plate, 200.0f);
  g.setColour(Colour(0xff2a2448));
  g.drawRoundedRectangle(plate.reduced(20.0f), 180.0f, 12.0f);

  const auto colourFor = [](juce_wchar c) -> std::optional<Colour> {
    switch (c) {
      case 'o': return Colour(0xff2b1f4f);  // 縁
      case 'k': return Colour(0xff8c6fd8);  // 筐体
      case 'n': return Colour(0xffb9a6f2);  // 肩のボタン
      case 'a': return Colour(0xff3a2c68);  // 十字キー
      case 'm': return Colour(0xff5b479c);  // ボタン・スピーカー
      case 's': return Colour(0xff7be08a);  // 画面
      case 'g': return Colour(0xffc4f7cb);  // 画面の光
      case 'e': return Colour(0xff1d2b22);  // 顔
      case 'c': return Colour(0xffe08a70);  // ほお
      default: return std::nullopt;
    }
  };
  const auto rows = CharacterView::sprite(Pose::Idle, 0);
  const int waveRows = 3;
  const int left = (SIZE - PIXEL * CharacterView::SPRITE_SIZE) / 2;
  const int top = (SIZE - PIXEL * (ROWS + 1 + waveRows)) / 2;
  for (int y = 0; y < ROWS; ++y) {
    for (int x = 0; x < CharacterView::SPRITE_SIZE; ++x) {
      if (const auto colour = colourFor(rows[TOP_ROW + y][x])) {
        g.setColour(*colour);
        g.fillRect(left + x * PIXEL, top + y * PIXEL, PIXEL, PIXEL);
      }
    }
  }
  // 矩形波（高 → 低を 4 歩ずつ）
  g.setColour(Colour(0xffffab5a));
  const int waveTop = top + (ROWS + 1) * PIXEL;
  for (int x = 0; x < CharacterView::SPRITE_SIZE; ++x) {
    const bool high = (x / 4) % 2 == 0;
    g.fillRect(left + x * PIXEL, waveTop + (high ? 0 : (waveRows - 1) * PIXEL), PIXEL, PIXEL);
    if (x % 4 == 0 && x > 0) {
      g.fillRect(left + x * PIXEL, waveTop, PIXEL, PIXEL * waveRows);
    }
  }
  return image;
}

std::bitset<128> keys(std::initializer_list<int> notes) {
  std::bitset<128> held;
  for (const int n : notes) {
    held.set((size_t)n);
  }
  return held;
}

// テスト用の演奏の様子
struct Play {
  PlayMonitor::Snapshot snapshot;
  // 押している鍵を替え、新しく弾いた音を数える
  PlayMonitor::Snapshot press(std::initializer_list<int> notes) {
    snapshot.held = keys(notes);
    snapshot.noteOns += (std::uint32_t)notes.size();
    snapshot.peak = 0.3f;
    return snapshot;
  }
  PlayMonitor::Snapshot release() {
    snapshot.held.reset();
    snapshot.peak = 0.0f;
    return snapshot;
  }
};

struct TempDir {
  File dir = File::getSpecialLocation(File::tempDirectory)
                 .getChildFile("SANA_8bit_Tests_" + String::toHexString(Random::getSystemRandom().nextInt64()));
  ~TempDir() { dir.deleteRecursively(); }
};

void render(Component& c) {
  Image img(Image::ARGB, jmax(1, c.getWidth()), jmax(1, c.getHeight()), true);
  Graphics g(img);
  c.paintEntireComponent(g, true);
}
}  // namespace

class CharacterTests : public UnitTest {
 public:
  CharacterTests() : UnitTest("Character", "GUI") {}

  void runTest() override {
    beginTest("PlayMonitor counts notes, tracks held keys and keeps the peak until it is read");
    {
      PlayMonitor monitor;
      MidiBuffer midi;
      midi.addEvent(MidiMessage::noteOn(1, 60, 1.0f), 0);
      midi.addEvent(MidiMessage::noteOn(1, 64, 1.0f), 1);
      midi.addEvent(MidiMessage::noteOn(1, 67, 1.0f), 2);
      midi.addEvent(MidiMessage::noteOff(1, 64), 3);
      AudioBuffer<float> audio(2, 64);
      audio.clear();
      audio.setSample(1, 10, -0.5f);
      monitor.process(midi, audio, 64);
      audio.setSample(1, 10, 0.25f);
      monitor.process({}, audio, 64);  // 小さいブロックでピークは下がらない

      auto s = monitor.take();
      expect(s.held == keys({60, 67}));
      expectEquals((int)s.noteOns, 3);
      expectWithinAbsoluteError(s.peak, 0.5f, 1.0e-6f);
      expectEquals(monitor.take().peak, 0.0f);

      MidiBuffer off;
      off.addEvent(MidiMessage::allNotesOff(1), 0);
      off.addEvent(MidiMessage::noteOn(1, 127, 1.0f), 1);
      audio.clear();
      monitor.process(off, audio, 64);
      s = monitor.take();
      expect(s.held == keys({127}));
      expectEquals((int)s.noteOns, 4);
    }

    beginTest("The processor feeds the PlayMonitor from its MIDI and output");
    {
      sana_test::ProcessorFixture f;
      using F = sana_test::ProcessorFixture;
      f.render(f.seconds(0.2), {F::noteOn(0, 60), F::noteOn(0, 64), F::noteOn(100, 67)});
      auto s = f.processor.getPlayMonitor().take();
      expect(s.held == keys({60, 64, 67}));
      expectEquals((int)s.noteOns, 3);
      expect(s.peak > 0.01f);
      f.render(f.seconds(0.1), {F::noteOff(0, 60), F::noteOff(0, 64), F::noteOff(0, 67)});
      s = f.processor.getPlayMonitor().take();
      expect(s.held.none());
      expectEquals((int)s.noteOns, 3);
    }

    beginTest("Chords are major, minor or neither");
    {
      expectEquals(CharacterBrain::chordQuality(keys({60, 64, 67})), 1);  // C
      expectEquals(CharacterBrain::chordQuality(keys({57, 60, 64})), -1);  // Am
      expectEquals(CharacterBrain::chordQuality(keys({64, 67, 72})), 1);  // C の転回形
      expectEquals(CharacterBrain::chordQuality(keys({48, 64, 67, 72})), 1);  // 重ねても C
      expectEquals(CharacterBrain::chordQuality(keys({62, 65, 69, 72})), -1);  // Dm7 はマイナー
      expectEquals(CharacterBrain::chordQuality(keys({60, 64})), 0);
      expectEquals(CharacterBrain::chordQuality(keys({60, 62, 64})), 0);
      expectEquals(CharacterBrain::chordQuality(keys({60, 66, 72})), 0);
    }

    beginTest("The built-in lines cover every event in Japanese and English");
    {
      const auto json = builtInJson();
      for (const auto* language : {"ja", "en"}) {
        const auto lines = CharacterLines::fromJson(json, language);
        expect(lines.complete(), language);
        for (const auto& event : CharacterLines::events()) {
          for (const auto& line : lines.lines(event)) {
            expect(line.length() <= 40, line);  // 小さな吹き出しに入る長さ
          }
        }
      }
      expect(CharacterLines::fromJson(json, "ja").lines("hello")[0] !=
             CharacterLines::fromJson(json, "en").lines("hello")[0]);
      expectEquals(CharacterLines::languageFor("ja-JP"), String("ja"));
      expectEquals(CharacterLines::languageFor("ja"), String("ja"));
      expectEquals(CharacterLines::languageFor("en-US"), String("en"));
      expectEquals(CharacterLines::languageFor("fr-FR"), String("en"));
      // 無い言語は英語
      expect(CharacterLines::fromJson(json, "fr").lines("hello") == CharacterLines::fromJson(json, "en").lines("hello"));
      expect(!CharacterLines::fromJson("{}", "en").complete());
      expect(CharacterLines::builtIn().complete());
    }

    beginTest("Play reactions keep at least the line gap, longer while playing");
    {
      CharacterBrain brain(CharacterLines::fromJson(builtInJson(), "en"));
      Play play;
      brain.update(0.0, play.snapshot);
      expectEquals(brain.lastEvent(), String("hello"));
      expect(brain.speech(0.0).isNotEmpty());
      expect(brain.pose(0.0) == Pose::Happy);

      brain.update(1000.0, play.press({60, 64, 67}));
      expectEquals(brain.lastEvent(), String("hello"));  // あいさつの直後は黙る
      brain.update(2000.0, play.release());

      // 弾いている間は 20 秒あける
      brain.update(15000.0, play.press({57, 60, 64}));
      expectEquals(brain.lastEvent(), String("hello"));
      brain.update(15500.0, play.release());
      // 弾き終わって 2 秒たてば、10 秒の間隔で話す
      brain.update(18000.0, play.snapshot);
      brain.update(18100.0, play.press({57, 60, 64}));
      expectEquals(brain.lastEvent(), String("hello"));  // 押した瞬間はまた「弾いている」
      brain.update(25000.0, play.press({62, 65, 69}));
      expectEquals(brain.lastEvent(), String("chordMinor"));
      expect(brain.pose(25000.0) == Pose::Happy);
      expect(brain.speech(25000.0).isNotEmpty());
      expect(brain.speech(40000.0).isEmpty());  // そのうち黙る
      expect(brain.pose(40000.0) == Pose::Idle);

      // 同じ和音を押したままなら繰り返さない
      brain.update(50000.0, play.snapshot);
      expect(brain.speech(50000.0).isEmpty());
      // 離して押し直すとまた反応する
      brain.update(60000.0, play.release());
      brain.update(80000.0, play.press({62, 65, 69}));
      expectEquals(brain.lastEvent(), String("chordMinor"));
      expect(brain.speech(80000.0).isNotEmpty());
      // 次の和音は間隔をあけてから
      brain.update(81000.0, play.release());
      brain.update(90000.0, play.press({60, 64, 67}));
      expect(brain.speech(90000.0).isEmpty());
      brain.update(91000.0, play.release());
      brain.update(110000.0, play.press({60, 64, 67}));
      expectEquals(brain.lastEvent(), String("chordMajor"));
    }

    beginTest("Fast playing, clipping, sleeping and waking up");
    {
      CharacterBrain brain(CharacterLines::fromJson(builtInJson(), "en"));
      Play play;
      brain.update(0.0, play.snapshot);
      // 1 秒に 8 音以上
      double t = 30000.0;
      for (int i = 0; i < 9; ++i, t += 100.0) {
        brain.update(t, play.press({60 + i}));
      }
      expectEquals(brain.lastEvent(), String("fast"));

      // 音割れ（間隔は守る）
      play.snapshot.peak = 1.5f;
      brain.update(t + 1000.0, play.snapshot);
      expectEquals(brain.lastEvent(), String("fast"));
      brain.update(t + 25000.0, play.snapshot);
      expectEquals(brain.lastEvent(), String("clip"));
      expect(brain.pose(t + 25000.0) == Pose::Surprised);

      // 何もしないと眠り、次の音で起きる
      t += 25000.0;
      brain.update(t + 30000.0, play.release());
      expect(brain.pose(t + 30000.0) != Pose::Sleeping);
      brain.update(t + 70000.0, play.snapshot);
      expectEquals(brain.lastEvent(), String("sleep"));
      expect(brain.pose(t + 70000.0) == Pose::Sleeping);
      expect(brain.pose(t + 200000.0) == Pose::Sleeping);
      brain.update(t + 200000.0, play.press({72}));
      expectEquals(brain.lastEvent(), String("wake"));
      expect(brain.pose(t + 200000.0) == Pose::Happy);
    }

    beginTest("AI events speak right away: thinking, the explanation, the limit and errors");
    {
      CharacterBrain brain(CharacterLines::fromJson(builtInJson(), "en"));
      Play play;
      brain.update(0.0, play.snapshot);
      brain.aiStarted(500.0);
      expectEquals(brain.lastEvent(), String("thinking"));
      expect(brain.pose(500.0) == Pose::Thinking);
      expect(brain.speech(60000.0).isNotEmpty());  // 考えている間は出したまま
      brain.update(120000.0, play.snapshot);
      expect(brain.pose(120000.0) == Pose::Thinking);  // 考えている間は眠らない

      brain.explain(121000.0, "  A brighter lead with a short echo.  ");
      expectEquals(brain.lastEvent(), String("explain"));
      expectEquals(brain.speech(121000.0), String("A brighter lead with a short echo."));
      expect(brain.pose(121000.0) == Pose::Happy);
      brain.explain(121500.0, {});
      expectEquals(brain.lastEvent(), String("done"));

      brain.aiFailed(122000.0, true);
      expectEquals(brain.lastEvent(), String("limit"));
      expect(brain.pose(122000.0) == Pose::Surprised);
      brain.aiFailed(122100.0, false);
      expectEquals(brain.lastEvent(), String("error"));

      // 同じセリフを続けて言わない
      String last = brain.speech(122100.0);
      for (int i = 0; i < 30; ++i) {
        brain.aiFailed(123000.0 + i, false);
        const auto line = brain.speech(123000.0 + i);
        expect(line != last, line);
        last = line;
      }
    }

    beginTest("Sprites are 20 x 20 for every pose and frame");
    {
      for (const auto pose : {Pose::Idle, Pose::Thinking, Pose::Happy, Pose::Surprised, Pose::Sleeping}) {
        expect(CharacterView::frameCount(pose) >= 2);
        for (int frame = -1; frame <= CharacterView::frameCount(pose); ++frame) {
          const auto rows = CharacterView::sprite(pose, frame);
          expectEquals(rows.size(), CharacterView::SPRITE_SIZE);
          for (const auto& row : rows) {
            expectEquals(row.length(), CharacterView::SPRITE_SIZE);
            expect(row.containsOnly(".oksgnaemc"), row);
          }
        }
        expect(CharacterView::sprite(pose, 0) != CharacterView::sprite(pose, 1));  // 動く
      }
    }

    beginTest("The app icon is drawn from the sprite (SANA_UPDATE_ICON=1 rewrites it)");
    {
      const auto icon = drawAppIcon();
      expectEquals(icon.getWidth(), 1024);
      const auto file =
          File(SANA_TESTS_DIR).getParentDirectory().getChildFile("Resources").getChildFile("icon").getChildFile("sana_icon.png");
      if (SystemStats::getEnvironmentVariable("SANA_UPDATE_ICON", {}) == "1") {
        TemporaryFile temp(file);
        {
          FileOutputStream out(temp.getFile());
          expect(out.openedOk() && PNGImageFormat().writeImageToStream(icon, out));
        }
        expect(temp.overwriteTargetFileWithTemporary());
      }
      expect(file.existsAsFile());
    }

    beginTest("The view only runs while visible and draws every pose");
    {
      PlayMonitor monitor;
      CharacterView view(monitor, CharacterLines::fromJson(builtInJson(), "en"));
      double now = 0.0;
      view.setClock([&now] { return now; });
      view.setSize(300, 110);
      expect(!view.isVisible() && !view.running());  // Component は最初は見えない
      view.setVisible(true);
      expect(view.running());

      view.tick();
      expectEquals(view.brain().lastEvent(), String("hello"));
      render(view);
      view.brain().aiStarted(now);
      render(view);
      now = 200000.0;
      view.brain().explain(now, "x");
      view.tick();
      render(view);
      now = 500000.0;
      view.tick();
      expect(view.brain().pose(now) == Pose::Sleeping);
      render(view);
      // 同じ時刻の tick では絵が変わらないので描き直さない。時間が進んでコマが変われば描き直す
      const int redraws = view.redrawCount();
      view.tick();
      view.tick();
      expectEquals(view.redrawCount(), redraws);
      now += 5000.0;
      view.tick();
      expect(view.redrawCount() > redraws, "a new frame is redrawn");
      view.setVisible(false);
      expect(!view.running());
    }

    beginTest("The editor always shows the character in the chat screen");
    {
      TempDir tmp;
      PluginProcessor p;
      EditorGUI editor(p, tmp.dir.getChildFile("editor.xml"));
      expect(editor.character().isVisible() && editor.character().running());
      expect(editor.character().getWidth() > 0 && editor.character().getHeight() > 0);
      // キャラクターはチャットの液晶の中、下のほう
      expect(editor.aiBar().getBounds().contains(editor.character().getBounds()));
      expect(editor.character().getY() > editor.aiBar().getY() + editor.aiBar().getHeight() / 3);
      render(editor);
    }

    beginTest("The AI bar reports generating, the selected explanation and failures");
    {
      expectEquals(AiClient::interpret({0, {}}).code, String("network"));
      expectEquals(AiClient::interpret({429, R"({"error": {"code": "limit_global"}})"}).code, String("limit"));
      expectEquals(AiClient::interpret({422, R"({"error": {"code": "refused"}})"}).code, String("refused"));
      expectEquals(AiClient::interpret({500, "x"}).code, String("failed"));
      expect(AiClient::interpret({200, R"({"proposals": []})"}).code.isEmpty());

      TempDir tmp;
      PluginProcessor p;
      sana_gui::AiBar bar(p);
      bar.setInstallIdFile(tmp.dir.getChildFile("ai.settings"));
      StringArray events;
      bar.onAiEvent = [&events](sana_gui::AiBar::Event event, const String& text) {
        events.add(String((int)event) + ":" + text);
      };
      expect(bar.pasteText(R"({"proposals": [
          {"name": "A", "explanation": "first one", "effects": {"reverb": {"mix": 10}}},
          {"name": "B", "explanation": "second one", "effects": {"chorus": {"mix": 30}}}]})")
                 .isEmpty());
      bar.select(1);
      bar.select(AiSession::ORIGINAL);
      expectEquals(events.joinIntoString("|"), String("1:first one|1:second one"));
      bar.discardAll();

      events.clear();
      AiClient::Response response{429, R"({"error": {"code": "limit_install", "message": "x"}})"};
      bar.setClient(std::make_unique<AiClient>("https://example.invalid/v1/generate",
                                               [&response](const String&, const String&, const String&) { return response; }));
      expect(bar.generate("bass"));
      expect(bar.client().waitForResult(5000));
      bar.pollClient();
      response = {0, {}};
      expect(bar.generate("bass"));
      expect(bar.client().waitForResult(5000));
      bar.pollClient();
      expectEquals(events.joinIntoString("|"), String("0:|2:limit|0:|2:network"));
    }
    beginTest("The character voice counts syllables and beeps quietly, then stops");
    {
      expectEquals(CharacterVoice::syllablesFor(""), 0);
      expectEquals(CharacterVoice::syllablesFor("   "), 0);
      expectEquals(CharacterVoice::syllablesFor("a"), 2);
      expectEquals(CharacterVoice::syllablesFor("Hello world"), 4);
      expectEquals(CharacterVoice::syllablesFor(String::fromUTF8("こんにちは")), 5);
      expectEquals(CharacterVoice::syllablesFor(String::repeatedString("x", 300)), CharacterVoice::MAX_SYLLABLES);

      const double rate = 48000.0;
      const int length = (int)(rate * 0.3);
      auto beep = [&](int syllables, std::uint32_t seed) {
        CharacterVoice voice;
        voice.prepare(rate);
        AudioBuffer<float> buffer(2, length);
        buffer.clear();
        voice.say(syllables, seed);
        for (int start = 0; start < length; start += 512) {
          AudioBuffer<float> block(buffer.getArrayOfWritePointers(), 2, start, jmin(512, length - start));
          voice.render(block, block.getNumSamples());
        }
        expect(!voice.active());
        return buffer;
      };
      const auto a = beep(3, 7);
      const int spoken = (int)(rate * (CharacterVoice::SYLLABLE_MS + CharacterVoice::GAP_MS) / 1000.0) * 3;
      expect(sana_test::peak(a, 0, spoken) > CharacterVoice::LEVEL * 0.9f);
      expect(sana_test::peak(a, 0, length) <= CharacterVoice::LEVEL + 1.0e-6f);
      expect(sana_test::peak(a, spoken, length) < 1.0e-9f);
      expect(std::abs(a.getSample(0, 0)) < 1.0e-9f);  // フェードインで始まる
      const auto b = beep(3, 7);
      bool same = true;
      for (int i = 0; i < length; ++i) {
        same = same && juce::exactlyEqual(a.getSample(1, i), b.getSample(1, i));
      }
      expect(same);
      expect(sana_test::peak(beep(0, 7), 0, length) < 1.0e-9f);

      CharacterVoice voice;
      voice.prepare(rate);
      AudioBuffer<float> buffer(1, 1000);
      buffer.clear();
      voice.say(10, 1);
      voice.render(buffer, 1000);
      expect(voice.active());
      voice.stop();
      buffer.clear();
      voice.render(buffer, 1000);
      expect(!voice.active());
      expect(sana_test::peak(buffer, 0, 1000) < 1.0e-9f);
    }

    beginTest("The voice never reaches the output of the plugin (only the standalone app)");
    {
      using F = sana_test::ProcessorFixture;
      sana_test::ProcessorFixture quiet;
      sana_test::ProcessorFixture talking;
      expect(!talking.processor.voiceEnabled());
      talking.processor.getCharacterVoice().say(10, 3);
      const auto x = quiet.render(quiet.seconds(0.3), {F::noteOn(0, 60)});
      const auto y = talking.render(talking.seconds(0.3), {F::noteOn(0, 60)});
      bool same = true;
      for (int ch = 0; ch < 2; ++ch) {
        for (int i = 0; i < x.getNumSamples(); ++i) {
          same = same && juce::exactlyEqual(x.getSample(ch, i), y.getSample(ch, i));
        }
      }
      expect(same);
    }

    beginTest("The view reports each new line once, and the voice setting round-trips");
    {
      PlayMonitor monitor;
      CharacterView view(monitor, CharacterLines::fromJson(builtInJson(), "en"));
      double now = 0.0;
      view.setClock([&now] { return now; });
      StringArray heard;
      view.onSpeak = [&heard](const String& text) { heard.add(text); };
      view.tick();
      expectEquals(heard.size(), 1);
      expectEquals(heard[0], view.brain().lastLine());
      now = 1000.0;
      view.tick();
      expectEquals(heard.size(), 1);
      view.brain().explain(now, "Brighter square lead");
      view.tick();
      expectEquals(heard.size(), 2);
      expectEquals(heard[1], String("Brighter square lead"));
      expectEquals(view.brain().spoken(), 2);

      sana_gui::EditorSettings s;
      expect(sana_gui::EditorSettings::fromXml(nullptr).characterVoice);
      s.characterVoice = false;
      const auto back = sana_gui::EditorSettings::fromXml(s.toXml().get());
      expect(!back.characterVoice);
      expect(back == s);
      expect(!(back == sana_gui::EditorSettings{}));

      // プラグイン（テストも同じ）では声のメニューを出さず、セリフで鳴らさない
      TempDir tmp;
      PluginProcessor p;
      EditorGUI editor(p, tmp.dir.getChildFile("editor.xml"));
      editor.character().tick();
      expect(!p.getCharacterVoice().active());
    }

    beginTest("The key click is short and quiet, release is softer, and only buttons and the flow map click");
    {
      const double rate = 48000.0;
      const int length = (int)(rate * 0.05);
      auto click = [&](bool releasing) {
        ClickSound sound;
        sound.prepare(rate);
        AudioBuffer<float> buffer(2, length);
        buffer.clear();
        expect(!sound.active());
        releasing ? sound.release() : sound.press();
        for (int start = 0; start < length; start += 256) {
          AudioBuffer<float> block(buffer.getArrayOfWritePointers(), 2, start, jmin(256, length - start));
          sound.render(block, block.getNumSamples());
        }
        expect(!sound.active());
        return buffer;
      };
      const auto press = click(false);
      const auto release = click(true);
      const int tail = (int)(rate * ClickSound::LENGTH_MS / 1000.0);
      expect(sana_test::peak(press, 0, tail) > ClickSound::LEVEL * 0.3f);
      expect(sana_test::peak(press, 0, length) <= ClickSound::LEVEL + 1.0e-6f);
      expect(sana_test::peak(press, tail, length) < 1.0e-9f);  // 25 ms で終わる
      expect(sana_test::peak(press, tail - 48, tail) < ClickSound::LEVEL * 0.01f);  // 打ち切る前に十分小さい
      expect(sana_test::peak(release, 0, tail) < sana_test::peak(press, 0, tail));

      TextButton enabled, disabled;
      disabled.setEnabled(false);
      Label label;
      expect(EditorGUI::makesClickSound(enabled));
      expect(!EditorGUI::makesClickSound(disabled));
      expect(!EditorGUI::makesClickSound(label));

      // プラグイン（テストも同じ）では押しても鳴らさない
      TempDir tmp;
      PluginProcessor p;
      EditorGUI editor(p, tmp.dir.getChildFile("editor.xml"));
      expect(EditorGUI::makesClickSound(editor.flowMap()));
      auto& tab = editor.tabButton(1);
      const auto centre = tab.getLocalBounds().getCentre().toFloat();
      const MouseEvent e(Desktop::getInstance().getMainMouseSource(), centre, ModifierKeys(), 0.0f, 0.0f, 0.0f, 0.0f,
                         0.0f, &tab, &tab, Time::getCurrentTime(), centre, Time::getCurrentTime(), 1, false);
      static_cast<MouseListener&>(editor).mouseDown(e);
      AudioBuffer<float> buffer(2, 256);
      buffer.clear();
      p.getClickSound().prepare(rate);
      p.getClickSound().render(buffer, 256);
      expect(!p.getClickSound().active());
    }
  }
};

static CharacterTests characterTests;
