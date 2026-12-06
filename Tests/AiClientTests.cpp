// SANA AI サーバーとの通信（§4.2、ステップ 6）: 送る本文・応答の読み方・インストール ID・
// モックの応答で AI バーの「生成」が 3 案の聴き比べまで届くこと・サーバーと共通の system プロンプト
#include <JuceHeader.h>

#include "AiClient.h"
#include "AiPrompt.h"
#include "DSP/PresetFormat.h"
#include "GUI/AiBar.h"
#include "PluginProcessor.h"
#include "TestHelpers.h"

namespace {
const char* const TEST_URL = "https://example.invalid/v1/generate";
const char* const ANSWER = R"({"proposals": [
    {"name": "Bright", "explanation": "brighter", "effects": {"reverb": {"mix": 10}}},
    {"name": "Soft", "explanation": "soft", "effects": {"chorus": {"mix": 35}}},
    {"name": "Odd", "explanation": "odd", "layers": {"master": {"volume": 40}}}]})";

struct TempFile {
  File file = File::getSpecialLocation(File::tempDirectory)
                  .getChildFile("sana_ai_id_" + String::toHexString(Random::getSystemRandom().nextInt()) +
                                ".settings");
  ~TempFile() { file.deleteFile(); }
};

// 送られた本文を覚えて、決まった応答を返すモック
struct MockServer {
  AiClient::Response response{200, ANSWER};
  String url;
  String body;
  int calls = 0;

  AiClient::Transport transport() {
    return [this](const String& u, const String& b) {
      url = u;
      body = b;
      ++calls;
      return response;
    };
  }
};

File schemaDir() { return File(SANA_TESTS_DIR).getParentDirectory().getChildFile("schema"); }
}  // namespace

class AiClientTests : public UnitTest {
 public:
  AiClientTests() : UnitTest("AI client", "GUI") {}

  void runTest() override {
    beginTest("The request body holds only the install ID, the request, the scope and the sound");
    {
      PluginProcessor p;
      const auto body = AiClient::requestBody("id", "  " + String::repeatedString("a", 250) + "  ",
                                              PresetFormat::SCOPE_LAYER2 | PresetFormat::SCOPE_EFFECTS,
                                              p.presetJson("Test"));
      const auto json = JSON::parse(body);
      auto* object = json.getDynamicObject();
      expect(object != nullptr);
      expectEquals(object->getProperties().size(), 4);
      expectEquals(json["installId"].toString(), String("id"));
      expectEquals(json["instruction"].toString().length(), AiClient::INSTRUCTION_MAX);
      expectEquals(JSON::toString(json["scope"], true), String(R"(["layer2", "effects"])"));
      expectEquals(json["preset"]["name"].toString(), String("Test"));
    }

    beginTest("Answers and errors turn into proposals or a message that points to Paste JSON");
    {
      auto ok = AiClient::interpret({200, ANSWER});
      expect(ok.ok);
      expectEquals(ok.json, String(ANSWER));
      const auto unreadable = AiClient::interpret({200, "<html>"});
      expect(!unreadable.ok);
      expect(unreadable.error.contains("Paste JSON"));
      expect(AiClient::interpret({0, {}}).error.contains("Can't reach"));
      expect(AiClient::interpret({429, R"({"error": {"code": "limit_install", "message": "x"}})"})
                 .error.contains("limit"));
      expect(AiClient::interpret({429, R"({"error": {"code": "limit_global", "message": "x"}})"})
                 .error.contains("Paste JSON still work"));
      expect(AiClient::interpret({400, R"({"error": {"code": "bad_request", "message": "instruction is empty"}})"})
                 .error.endsWith("instruction is empty"));
      expect(AiClient::interpret({422, R"({"error": {"code": "refused", "message": "x"}})"})
                 .error.contains("Try another request"));
      const auto failed = AiClient::interpret({502, "oops"});
      expect(!failed.ok);
      expect(failed.error.contains("(502)"));
    }

    beginTest("The install ID is made once and kept");
    {
      TempFile temp;
      const auto id = AiClient::installId(temp.file);
      expectEquals(id.length(), 36);
      expect(temp.file.existsAsFile());
      expectEquals(AiClient::installId(temp.file), id);
      temp.file.replaceWithText("not a properties file");
      const auto renewed = AiClient::installId(temp.file);
      expectEquals(renewed.length(), 36);
      expect(renewed != id);
    }

    beginTest("The client sends on a background thread and hands the answer over once");
    {
      MockServer server;
      AiClient client(TEST_URL, server.transport());
      expect(client.configured());
      expect(!client.take().has_value());
      expect(client.start("{}"));
      expect(client.waitForResult(5000));
      expectEquals(server.url, String(TEST_URL));
      expectEquals(server.body, String("{}"));
      auto result = client.take();
      expect(result.has_value() && result->ok);
      expect(!client.take().has_value());

      AiClient unset({}, server.transport());
      expect(!unset.configured());
      expect(!unset.start("{}"));
      expectEquals(server.calls, 1);
    }

    beginTest("Closing while a request is out drops its answer");
    {
      WaitableEvent release;
      {
        AiClient client(TEST_URL, [&release](const String&, const String&) {
          release.wait(2000);
          return AiClient::Response{200, ANSWER};
        });
        expect(client.start("{}"));
        expect(client.busy());
        expect(!client.start("{}"));
        release.signal();
      }
      expect(true);  // 落ちずに閉じられる
    }

    beginTest("Generate on the AI bar sends the request and opens the 3 proposals");
    {
      TempFile temp;
      PluginProcessor p;
      MockServer server;
      sana_gui::AiBar bar(p);
      bar.setInstallIdFile(temp.file);
      bar.setClient(std::make_unique<AiClient>(TEST_URL, server.transport()));
      bar.setScope(PresetFormat::SCOPE_EFFECTS);

      expect(!bar.generate("   "));
      expect(bar.statusText().contains("Write the sound"));
      expect(bar.generate("a soft pad"));
      expectEquals(bar.statusText(), String("Generating..."));
      expect(bar.client().waitForResult(5000));
      bar.pollClient();
      expectEquals(bar.session().size(), 3);
      expectEquals(bar.session().auditioning(), 0);

      const auto sent = JSON::parse(server.body);
      expectEquals(sent["instruction"].toString(), String("a soft pad"));
      expectEquals(sent["installId"].toString(), AiClient::installId(temp.file));
      expectEquals(JSON::toString(sent["scope"], true), String(R"(["effects"])"));
      // 変更範囲の外（master）は棄却される
      expect(bar.session().proposal(2).result.rejected.size() > 0);
      bar.discardAll();
    }

    beginTest("A failed Generate shows the reason and keeps the sound");
    {
      TempFile temp;
      PluginProcessor p;
      MockServer server;
      server.response = {429, R"({"error": {"code": "limit_global", "message": "x"}})"};
      sana_gui::AiBar bar(p);
      bar.setInstallIdFile(temp.file);
      bar.setClient(std::make_unique<AiClient>(TEST_URL, server.transport()));
      expect(bar.generate("bass"));
      expect(bar.client().waitForResult(5000));
      bar.pollClient();
      expect(!bar.session().active());
      expect(bar.statusText().contains("limit"));
      expect(bar.generate("bass again"));  // もう一度送れる
      expect(bar.client().waitForResult(5000));
      bar.pollClient();
      expectEquals(server.calls, 2);

      bar.setClient(std::make_unique<AiClient>(String(), server.transport()));
      expect(!bar.generate("bass"));
      expect(bar.statusText().contains("isn't set up"));
    }

    beginTest("The server reads the same system prompt (schema/system_prompt.txt)");
    {
      const auto text = AiPrompt::systemPrompt();
      const auto file = schemaDir().getChildFile("system_prompt.txt");
      if (SystemStats::getEnvironmentVariable("SANA_UPDATE_SCHEMA", {}) == "1") {
        expect(file.replaceWithText(text, false, false, "\n"));
      } else {
        expect(file.existsAsFile(), "missing " + file.getFullPathName() + " (run with SANA_UPDATE_SCHEMA=1)");
        expect(file.loadFileAsString().replace("\r\n", "\n") == text,
               "system_prompt.txt is out of date (run the tests with SANA_UPDATE_SCHEMA=1 and commit it)");
      }
    }
  }
};

static AiClientTests aiClientTests;
