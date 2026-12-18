// 簡単にした編集（SimpleSteps: ステップ数・速さ・型・波形・明るさ）と、チャットのヘルプ（Help）のテスト
#include <JuceHeader.h>

#include <algorithm>
#include <iterator>

#include "DSP/SimpleSteps.h"
#include "GUI/Help.h"

using StepTable::RowKind;
using StepTable::Row;

class SimpleStepsTests : public UnitTest {
 public:
  SimpleStepsTests() : UnitTest("Simple steps", "DSP") {}

  void runTest() override {
    beginTest("Step count and speed snap to the fixed choices");
    {
      expectEquals(SimpleSteps::nextStepCount(16, +1), 32);
      expectEquals(SimpleSteps::nextStepCount(16, -1), 8);
      expectEquals(SimpleSteps::nextStepCount(32, +1), 32);
      expectEquals(SimpleSteps::nextStepCount(4, -1), 4);
      expectEquals(SimpleSteps::nextStepCount(10, +1), 16, "an odd count goes to the next choice up");
      expectEquals(SimpleSteps::nextStepCount(10, -1), 8);
      expectEquals(SimpleSteps::nextSpeed(60, +1), 90);
      expectEquals(SimpleSteps::nextSpeed(60, -1), 45);
      expectEquals(SimpleSteps::nextSpeed(120, +1), 120);
      expectEquals(SimpleSteps::nextSpeed(10, -1), 10);
      expectEquals(SimpleSteps::nextSpeed(50, +1), 60, "a speed between choices goes to the next choice");
      expectEquals(SimpleSteps::nextDivision(16, +1), 32);
      expectEquals(SimpleSteps::nextDivision(4, -1), 4);

      Row row;
      row.steps = {1, 2, 3};
      expectEquals(SimpleSteps::stepsPerSecond(row), 60, "a new row is one chip frame per step");
      SimpleSteps::applyDefaultSpeed(row, RowKind::Volume);
      expectEquals(SimpleSteps::stepsPerSecond(row), SimpleSteps::defaultsFor(RowKind::Volume).stepsPerSecond);
      expect(SimpleSteps::stepRowSpeed(row, +1));
      expectEquals(SimpleSteps::stepsPerSecond(row), SimpleSteps::nextSpeed(SimpleSteps::defaultsFor(RowKind::Volume).stepsPerSecond, +1));
      row.length.ms = 1000.0f / 120.0f;
      expect(!SimpleSteps::stepRowSpeed(row, +1), "already the fastest");
      for (const auto kind : SimpleSteps::ROWS) {
        const auto d = SimpleSteps::defaultsFor(kind);
        expect(std::find(std::begin(SimpleSteps::STEP_COUNTS), std::end(SimpleSteps::STEP_COUNTS), d.steps) != std::end(SimpleSteps::STEP_COUNTS));
        expect(std::find(std::begin(SimpleSteps::SPEEDS), std::end(SimpleSteps::SPEEDS), d.stepsPerSecond) != std::end(SimpleSteps::SPEEDS));
      }
    }

    beginTest("Every tile matches itself at every step count");
    {
      for (const auto kind : SimpleSteps::ROWS) {
        if (kind == RowKind::Wave) {
          continue;
        }
        const auto& tiles = SimpleSteps::tilesFor(kind);
        expect(!tiles.empty());
        for (int i = 0; i < (int)tiles.size(); ++i) {
          for (const int n : SimpleSteps::STEP_COUNTS) {
            const auto row = SimpleSteps::makeTile(kind, i, n);
            expectEquals(SimpleSteps::matchTile(kind, row), i, String(tiles[(size_t)i].en) + " " + String(n));
            expect(row.isEmpty() || (int)row.steps.size() == n);
          }
        }
        expectEquals(SimpleSteps::matchTile(kind, Row{}), kind == RowKind::Volume ? -1 : 0, "empty = None");
      }
    }

    beginTest("Changing a row's step count keeps its tile, loop and speed, and skips empty rows");
    {
      StepTable::Table table;
      auto& volume = table.rows[(size_t)RowKind::Volume];
      volume = SimpleSteps::makeTile(RowKind::Volume, 3, 16);  // Tremolo（くり返す）
      volume.length.ms = 1000.0f / 30.0f;
      auto& arp = table.rows[(size_t)RowKind::Arpeggio];
      arp.steps = {0, 1, 2, 3, 4, 5};  // 型でない行
      SimpleSteps::setRowStepCount(volume, RowKind::Volume, 8);
      expectEquals((int)volume.steps.size(), 8);
      expectEquals(SimpleSteps::matchTile(RowKind::Volume, volume), 3);
      expect(SimpleSteps::loops(volume));
      expectEquals(SimpleSteps::stepsPerSecond(volume), 30, "the speed is kept");
      SimpleSteps::setRowStepCount(arp, RowKind::Arpeggio, 8);
      expectEquals((int)arp.steps.size(), 8);
      expectEquals(arp.at(7), 5, "the last step is held");
      auto& cutoff = table.rows[(size_t)RowKind::Cutoff];
      SimpleSteps::setRowStepCount(cutoff, RowKind::Cutoff, 8);
      expect(cutoff.isEmpty());
    }

    beginTest("Repeat on and off");
    {
      auto row = SimpleSteps::makeTile(RowKind::Volume, 0, 8);  // Pluck（1 回）
      expect(!SimpleSteps::loops(row));
      SimpleSteps::setLoops(row, RowKind::Volume, true);
      expect(SimpleSteps::loops(row));
      SimpleSteps::setLoops(row, RowKind::Volume, false);
      expect(!SimpleSteps::loops(row));
      Row empty;
      SimpleSteps::setLoops(empty, RowKind::Volume, true);
      expect(empty.isEmpty(), "nothing to repeat");
    }

    beginTest("A release point splits a repeating row: the part before it loops while held");
    {
      auto row = SimpleSteps::makeTile(RowKind::Volume, 0, 8);
      expectEquals(SimpleSteps::releaseStep(row), -1);
      SimpleSteps::setRelease(row, RowKind::Volume, 5);
      expectEquals(SimpleSteps::releaseStep(row), 5);
      expect(!SimpleSteps::loops(row), "a once row stays once");
      SimpleSteps::setLoops(row, RowKind::Volume, true);
      expectEquals(row.loopStart, 0);
      expectEquals(row.loopEnd, 4);
      SimpleSteps::setRelease(row, RowKind::Volume, 3);  // 動かしてもくり返しは手前まで
      expectEquals(row.loopEnd, 2);
      SimpleSteps::setRelease(row, RowKind::Volume, -1);  // 外すと行全体をくり返す
      expectEquals(SimpleSteps::releaseStep(row), -1);
      expectEquals(row.loopEnd, row.lastIndex());
      Row empty;
      SimpleSteps::setRelease(empty, RowKind::Volume, 2);
      expectEquals(SimpleSteps::releaseStep(empty), -1);
    }

    beginTest("Brightness is one flat cutoff row; 100 means no row");
    {
      Row cutoff;
      expectEquals(SimpleSteps::brightness(cutoff), 100);
      SimpleSteps::setBrightness(cutoff, 40, 8);
      expectEquals(SimpleSteps::brightness(cutoff), 40);
      expectEquals((int)cutoff.steps.size(), 8);
      cutoff.steps[3] = 10;
      expectEquals(SimpleSteps::brightness(cutoff), -1, "a row that moves");
      SimpleSteps::setBrightness(cutoff, 100, 8);
      expect(cutoff.isEmpty());
      SimpleSteps::setBrightness(cutoff, -5, 0);
      expectEquals(SimpleSteps::brightness(cutoff), 0);
      expectEquals((int)cutoff.steps.size(), SimpleSteps::DEFAULT_STEPS);
    }

    beginTest("Wave tiles fill the row and are recognised again");
    {
      for (int t = 0; t < (int)SimpleSteps::waveTiles().size(); ++t) {
        Patch::Layer layer;
        SimpleSteps::applyWaveTile(layer, t, 16);
        expectEquals(SimpleSteps::matchWaveTile(layer), t, SimpleSteps::waveTiles()[(size_t)t].en);
      }
      Patch::Layer layer;
      expectEquals(SimpleSteps::matchWaveTile(layer), 0, "an empty row plays slot A (square)");
    }

    beginTest("Painting a wave reuses slots and stops when all four are in use");
    {
      Patch::Layer layer;
      SimpleSteps::applyWaveTile(layer, 0, 8);  // 全部 Square
      expect(SimpleSteps::paintWave(layer, 1, Wave::Shape::Saw, 8));
      expect(SimpleSteps::paintWave(layer, 2, Wave::Shape::Triangle, 8));
      expect(SimpleSteps::paintWave(layer, 3, Wave::Shape::NoiseLong, 8));
      expect(SimpleSteps::paintWave(layer, 4, Wave::Shape::Saw, 8), "an existing slot");
      expect(!SimpleSteps::paintWave(layer, 5, Wave::Shape::Square25, 8), "no free slot");
      expect(SimpleSteps::slotAt(layer, 5) == Wave::Slot::builtin(Wave::Shape::Square50));
      // 1 か所だけで使っている枠は、そこを塗り替えるなら使い回せる
      expect(SimpleSteps::paintWave(layer, 2, Wave::Shape::Square25, 8));
      expect(SimpleSteps::slotAt(layer, 2) == Wave::Slot::builtin(Wave::Shape::Square25));
      expect(SimpleSteps::slotAt(layer, 1) == Wave::Slot::builtin(Wave::Shape::Saw));
      expect(SimpleSteps::slotAt(layer, 4) == Wave::Slot::builtin(Wave::Shape::Saw));
      expect(!SimpleSteps::paintWave(layer, 8, Wave::Shape::Saw, 8), "outside the row");

      Patch::Layer hit;
      SimpleSteps::applyWaveTile(hit, (int)SimpleSteps::waveTiles().size() - 1, 16);
      expect(SimpleSteps::paintWave(hit, 5, Wave::Shape::Saw, 16), "a free slot after Hit");
    }
  }
};

class HelpTests : public UnitTest {
 public:
  HelpTests() : UnitTest("Help", "GUI") {}

  void runTest() override {
    beginTest("Every topic answers its own name as a question");
    {
      const auto topics = sana_gui::Help::topics();
      expect(topics.size() >= 10);
      for (const auto& topic : topics) {
        if (topic == "ai") {
          continue;  // 「ai」は多くの英単語に含まれるので、話題の語にしていない
        }
        const auto answer = sana_gui::Help::answer("What is " + topic + "?");
        expect(answer.has_value(), topic);
        if (answer) {
          expectEquals(answer->topic, topic);
          expect(answer->text.isNotEmpty(), topic);
        }
      }
    }

    beginTest("Sound requests are not taken as questions");
    {
      expect(!sana_gui::Help::answer("make it brighter").has_value());
      expect(!sana_gui::Help::answer("").has_value());
      expect(sana_gui::Help::looksLikeQuestion("where is portamento?"));
      expect(sana_gui::Help::looksLikeQuestion(String::fromUTF8("ポルタメントってどこ？")));
      expect(!sana_gui::Help::looksLikeQuestion(String::fromUTF8("もっと明るくして")));
      // 「？」が付いていても、音を変えるお願いは AI に回す
      expect(!sana_gui::Help::looksLikeQuestion(String::fromUTF8("もっと明るくできる？")));
      expect(!sana_gui::Help::looksLikeQuestion("can you make it softer?"));
      // 言葉だけで答える話題（鳴らし方など）でも、お願いなら答えない
      expect(!sana_gui::Help::answer(String::fromUTF8("和音っぽくして")).has_value());
      expect(!sana_gui::Help::answer(String::fromUTF8("モノにしてもっと太く")).has_value());
      // はっきりした質問は、お願いの言葉が混ざっていても答える
      expect(sana_gui::Help::answer(String::fromUTF8("ポルタメントをかけたいけどどこ？")).has_value());
      expect(sana_gui::Help::answer("mono").has_value());
    }

    beginTest("Portamento points to the detailed settings");
    {
      const auto answer = sana_gui::Help::answer("Where is portamento?");
      expect(answer.has_value());
      if (answer) {
        expectEquals(answer->topic, String("portamento"));
        expect(answer->hasPlace());
        expect(answer->screen == sana_gui::Screen::Settings);
      }
      const auto ja = sana_gui::Help::answer(String::fromUTF8("ポルタメントってどこ？"));
      expect(ja.has_value() && ja->topic == "portamento");
    }
  }
};

static SimpleStepsTests simpleStepsTests;
static HelpTests helpTests;
