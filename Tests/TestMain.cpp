// SANA 8bit VST のユニットテスト実行用コンソールアプリ。
// 使い方: SANA_8bit_Tests [カテゴリ名]   （カテゴリ: DSP / Parameters / GUI / Processor / Golden / Performance）
// 失敗が1件でもあれば終了コード 1 を返す。
#include <JuceHeader.h>

#include "GUI/FlowMap.h"

int main(int argc, char* argv[]) {
  ScopedJuceInitialiser_GUI juceInit;
  sana_gui::forceJapanese(0);  // 画面の文字は英語で確かめる

  // 進み具合をその場で出す（落ちたときにどのテストか分かるように）
  struct Runner : UnitTestRunner {
    void logMessage(const String& message) override { std::cout << message << std::endl; }
  } runner;
  runner.setAssertOnFailure(false);
  runner.setPassesAreLogged(false);

  const String category = argc > 1 ? String(argv[1]) : String();
  if (category.isEmpty()) {
    runner.runAllTests();
  } else {
    runner.runTestsInCategory(category);
  }

  int totalPasses = 0;
  int totalFailures = 0;
  std::cout << "\n==== SANA_8bit_Tests summary ====\n";
  for (int i = 0; i < runner.getNumResults(); ++i) {
    const auto* r = runner.getResult(i);
    totalPasses += r->passes;
    totalFailures += r->failures;
    std::cout << (r->failures == 0 ? "[PASS] " : "[FAIL] ") << r->unitTestName << " / "
              << r->subcategoryName << "  (" << r->passes << " passed, " << r->failures
              << " failed)\n";
    for (const auto& m : r->messages) {
      std::cout << "    " << m << "\n";
    }
  }
  std::cout << "Total: " << runner.getNumResults() << " test cases, " << totalPasses
            << " checks passed, " << totalFailures << " failed\n";

  if (runner.getNumResults() == 0) {
    std::cout << "No tests were run.\n";
    return 1;
  }
  return totalFailures > 0 ? 1 : 0;
}
