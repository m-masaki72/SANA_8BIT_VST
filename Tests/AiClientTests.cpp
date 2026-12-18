// SANA AI サーバーとの通信（§4.2、ステップ 6）: 送る本文・応答の読み方・インストール ID・
// モックの応答で AI バーの「生成」が 3 案の聴き比べまで届くこと・サーバーと共通の system プロンプト
#include <JuceHeader.h>

#include "AiClient.h"
#include "AiPrompt.h"
#include "AiSignature.h"
#include "DSP/PresetFormat.h"
#include "GUI/AiBar.h"
#include "PluginProcessor.h"
#include "TestHelpers.h"

#include <cstring>
#include <string>

namespace {
const char* const TEST_URL = "https://example.invalid/v1/generate";
const char* const TEST_SECRET = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
const char* const ANSWER = R"({"proposals": [
    {"name": "Bright", "explanation": "brighter", "effects": {"reverb": {"mix": 10}}},
    {"name": "Soft", "explanation": "soft", "effects": {"chorus": {"mix": 35}}},
    {"name": "Odd", "explanation": "odd", "effects": {"reverb": {"mix": 30}}, "layers": {"master": {"volume": 40}}}]})";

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
  String headers;
  int calls = 0;

  AiClient::Transport transport() {
    return [this](const String& u, const String& b, const String& h) {
      url = u;
      body = b;
      headers = h;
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

    beginTest("SHA-256 and HMAC-SHA256 match the standard vectors and the server's signature");
    {
      const auto hex = [](const std::array<std::uint8_t, 32>& d) { return String::toHexString(d.data(), 32, 0); };
      expectEquals(hex(AiSignature::sha256("", 0)),
                   String("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"));
      expectEquals(hex(AiSignature::sha256("abc", 3)),
                   String("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));
      const char* twoBlocks = "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";  // 56 バイト: 長さが次のブロックに回る
      expectEquals(hex(AiSignature::sha256(twoBlocks, std::strlen(twoBlocks))),
                   String("248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1"));
      const std::string million(1000000, 'a');
      expectEquals(hex(AiSignature::sha256(million.data(), million.size())),
                   String("cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0"));
      // RFC 4231 テストケース 2
      expectEquals(hex(AiSignature::hmacSha256(MemoryBlock("Jefe", 4), MemoryBlock("what do ya want for nothing?", 28))),
                   String("5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843"));
      // server/test/signature.test.ts と同じ値（ずれたらプラグインとサーバーの署名が合わない）
      expectEquals(AiSignature::sign(TEST_SECRET, 1796558400, String::fromUTF8(u8"{\"instruction\": \"やわらかいパッド\"}")),
                   String("1abef870dd7b9e32b77e482e3ddb1488181ffdcb55a81b588e0026eb89f20694"));
    }

    beginTest("Signed requests carry the time and the signature, and resend once with the server's clock");
    {
      MockServer server;
      AiClient client(TEST_URL, server.transport(), TEST_SECRET);
      expect(client.start("{}"));
      expect(client.waitForResult(5000));
      const auto headers = StringArray::fromLines(server.headers);
      expectEquals(headers.size(), 3);
      expectEquals(headers[0], String("Content-Type: application/json"));
      const auto time = headers[1].fromFirstOccurrenceOf("X-Sana-Time: ", false, false).getLargeIntValue();
      expect(std::abs(time - Time::currentTimeMillis() / 1000) < 60);
      expectEquals(headers[2], "X-Sana-Signature: " + AiSignature::sign(TEST_SECRET, time, "{}"));

      MockServer unsigned_;
      AiClient plain(TEST_URL, unsigned_.transport(), {});
      expect(plain.start("{}"));
      expect(plain.waitForResult(5000));
      expectEquals(unsigned_.headers, String("Content-Type: application/json"));

      StringArray sent;
      AiClient skewed(TEST_URL,
                      [&sent](const String&, const String&, const String& h) -> AiClient::Response {
                        sent.add(h);
                        if (sent.size() == 1)
                          return {401, R"({"error": {"code": "clock", "message": "x", "time": 1796558400}})"};
                        return {200, ANSWER};
                      },
                      TEST_SECRET);
      expect(skewed.start("{}"));
      expect(skewed.waitForResult(5000));
      expectEquals(sent.size(), 2);
      expect(sent[1].contains("X-Sana-Time: 1796558400\r\nX-Sana-Signature: " + AiSignature::sign(TEST_SECRET, 1796558400, "{}")));
      const auto ok = skewed.take();
      expect(ok.has_value() && ok->ok);

      sent.clear();
      AiClient refused(TEST_URL,
                       [&sent](const String&, const String&, const String& h) -> AiClient::Response {
                         sent.add(h);
                         return {401, R"({"error": {"code": "unauthorized", "message": "x"}})"};
                       },
                       TEST_SECRET);
      expect(refused.start("{}"));
      expect(refused.waitForResult(5000));
      expectEquals(sent.size(), 1);
      const auto no = refused.take();
      expect(no.has_value() && !no->ok && no->error.contains("can't use the AI server") && no->error.contains("Paste JSON"));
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
        AiClient client(TEST_URL, [&release](const String&, const String&, const String&) {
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
      bar.setTarget(PresetFormat::SCOPE_EFFECTS, "Effects");
      bar.setAll(false);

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

    beginTest("Generate sends the original sound and reads the answer in the scope it was sent with");
    {
      TempFile temp;
      PluginProcessor p;
      MockServer server;
      sana_gui::AiBar bar(p);
      bar.setInstallIdFile(temp.file);
      bar.setClient(std::make_unique<AiClient>(TEST_URL, server.transport()));
      bar.setTarget(PresetFormat::SCOPE_EFFECTS, "Effects");
      bar.setAll(false);
      const auto original = JSON::toString(p.presetJson(p.getPresetName()));

      bar.pasteText(ANSWER);  // 1 案目（reverb 10）を聴いている
      expect(bar.generate("a soft pad"));
      expect(!bar.session().active(), "auditioning stops before sending");
      expect(!bar.generate("again"), "one request at a time");
      bar.setTarget(PresetFormat::SCOPE_ALL, "All");  // 待っている間に画面を変える
      expect(bar.client().waitForResult(5000));
      bar.pollClient();
      expectEquals(JSON::toString(JSON::parse(server.body)["preset"]), original);
      expectEquals(bar.session().size(), 3);
      expect(bar.session().proposal(2).result.rejected.size() > 0, "still read in the effects scope");
      bar.discardAll();
    }

    beginTest("Paste JSON while waiting wins over the answer that comes later");
    {
      TempFile temp;
      PluginProcessor p;
      MockServer server;
      sana_gui::AiBar bar(p);
      bar.setInstallIdFile(temp.file);
      bar.setClient(std::make_unique<AiClient>(TEST_URL, server.transport()));
      expect(bar.generate("a soft pad"));
      expect(bar.client().waitForResult(5000));
      expect(bar.pasteText(R"({"proposals": [{"name": "Mine", "effects": {"chorus": {"mix": 5}}}]})").isEmpty());
      bar.pollClient();
      expectEquals(bar.session().size(), 1);
      expectEquals(bar.session().proposal(0).result.name, String("Mine"));
      expect(bar.generate("next"), "the next request can go");
      expect(bar.client().waitForResult(5000));
      bar.pollClient();
      expectEquals(bar.session().size(), 3);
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
