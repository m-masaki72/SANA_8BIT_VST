#include "AiClient.h"

#include "DSP/PresetFormat.h"
#include "GUI/EditorSettings.h"

// 公開後に workers.dev の URL を入れる（§8）。空のあいだは「生成」から JSON 貼付へ案内する
const char* const AiClient::ENDPOINT = "https://sana-8bit-ai.m-masaki7272.workers.dev/v1/generate";

namespace {
const char* const SCOPE_NAMES[] = {"layer1", "layer2", "effects", "layers"};
const char* const FALLBACK = " Use Prompt and Paste JSON instead.";

bool isInstallId(const juce::String& text) {
  return text.length() == 36 && text.containsOnly("0123456789abcdef-") && text.substring(8, 9) == "-" &&
         text.substring(13, 14) == "-" && text.substring(18, 19) == "-" && text.substring(23, 24) == "-";
}
}  // namespace

class AiClient::Worker : public juce::Thread {
 public:
  Worker(AiClient& owner, juce::String body) : Thread("SANA AI request"), _owner(owner), _body(std::move(body)) {}

  void run() override {
    const auto response = _owner.post(_body);
    auto result = interpret(response);
    {
      const std::lock_guard<std::mutex> guard(_owner._lock);
      if (_owner._cancelled) {
        return;
      }
      _owner._result = std::move(result);
    }
    done.signal();
  }

  juce::WaitableEvent done{true};  // 手動リセット: 届いた後は何度見ても true

 private:
  AiClient& _owner;
  juce::String _body;
};

AiClient::AiClient(juce::String endpoint, Transport transport, juce::String secret)
    : _endpoint(std::move(endpoint)), _transport(std::move(transport)), _secret(std::move(secret)) {}

AiClient::~AiClient() {
  {
    const std::lock_guard<std::mutex> guard(_lock);
    _cancelled = true;
    if (_stream != nullptr) {
      _stream->cancel();
    }
  }
  if (_worker != nullptr) {
    _worker->stopThread(10000);
  }
}

bool AiClient::busy() const {
  return _worker != nullptr && _worker->isThreadRunning() && !_worker->done.wait(0);
}

bool AiClient::start(const juce::String& body) {
  if (!configured() || busy()) {
    return false;
  }
  {
    const std::lock_guard<std::mutex> guard(_lock);
    _result.reset();
  }
  if (_worker != nullptr) {
    _worker->waitForThreadToExit(1000);  // 結果を渡し終えたスレッドの後始末
  }
  _worker = std::make_unique<Worker>(*this, body);
  _worker->startThread();
  return true;
}

std::optional<AiClient::Result> AiClient::take() {
  const std::lock_guard<std::mutex> guard(_lock);
  auto result = std::move(_result);
  _result.reset();
  return result;
}

bool AiClient::waitForResult(int timeoutMs) { return _worker != nullptr && _worker->done.wait(timeoutMs); }

juce::String AiClient::headersFor(const juce::String& secret, juce::int64 time, const juce::String& body) {
  juce::String headers("Content-Type: application/json");
  if (secret.isNotEmpty()) {
    headers << "\r\n" << AiSignature::TIME_HEADER << ": " << time << "\r\n"
            << AiSignature::SIGNATURE_HEADER << ": " << AiSignature::sign(secret, time, body);
  }
  return headers;
}

AiClient::Response AiClient::post(const juce::String& body) {
  const auto sendWith = [this, &body](juce::int64 time) {
    const auto headers = headersFor(_secret, time, body);
    return _transport ? _transport(_endpoint, body, headers) : send(body, headers);
  };
  auto response = sendWith(juce::Time::currentTimeMillis() / 1000);
  if (response.status == 401 && _secret.isNotEmpty()) {
    const auto error = juce::JSON::parse(response.body).getProperty("error", {});
    const auto serverTime = error.getProperty("time", {});
    if (error.getProperty("code", {}).toString() == "clock" && (serverTime.isInt() || serverTime.isInt64() || serverTime.isDouble())) {
      response = sendWith(static_cast<juce::int64>(serverTime));
    }
  }
  return response;
}

AiClient::Response AiClient::send(const juce::String& body, const juce::String& headers) {
  auto stream = std::make_unique<juce::WebInputStream>(juce::URL(_endpoint).withPOSTData(body), true);
  stream->withExtraHeaders(headers)
      .withConnectionTimeout(TIMEOUT_MS)
      .withNumRedirectsToFollow(0);
  juce::WebInputStream* raw = nullptr;
  {
    const std::lock_guard<std::mutex> guard(_lock);
    if (_cancelled) {
      return {};
    }
    _stream = std::move(stream);
    raw = _stream.get();
  }
  Response response;
  if (raw->connect(nullptr)) {
    response.status = raw->getStatusCode();
    response.body = raw->readEntireStreamAsString();
  }
  const std::lock_guard<std::mutex> guard(_lock);
  _stream.reset();
  return response;
}

juce::String AiClient::requestBody(const juce::String& installId, const juce::String& instruction, int scope,
                                   const juce::var& preset) {
  juce::Array<juce::var> scopes;
  for (int i = 0; i < 4; ++i) {
    if ((scope & (1 << i)) != 0) {
      scopes.add(juce::String(SCOPE_NAMES[i]));
    }
  }
  auto* object = new juce::DynamicObject();
  object->setProperty("installId", installId);
  object->setProperty("instruction", instruction.trim().substring(0, INSTRUCTION_MAX));
  object->setProperty("scope", scopes);
  object->setProperty("preset", preset);
  return juce::JSON::toString(juce::var(object), true);
}

AiClient::Result AiClient::interpret(const Response& response) {
  Result result;
  if (response.status == 0) {
    result.error = juce::String("Can't reach the AI server.") + FALLBACK;
    result.code = "network";
    return result;
  }
  const auto json = juce::JSON::parse(response.body);
  if (response.status == 200) {
    if (json.getProperty("proposals", {}).isArray()) {
      result.ok = true;
      result.json = response.body;
    } else {
      result.error = juce::String("The AI server's answer can't be read.") + FALLBACK;
      result.code = "failed";
    }
    return result;
  }
  const auto error = json.getProperty("error", {});
  const auto code = error.getProperty("code", {}).toString();
  if (code == "limit_install" || code == "limit_global") {
    result.error = "Today's AI limit is reached. Prompt and Paste JSON still work.";
    result.code = "limit";
  } else if (code == "refused") {
    result.error = "The AI couldn't make this sound. Try another request.";
    result.code = "refused";
  } else if (response.status == 401) {
    result.error = juce::String("This build of SANA can't use the AI server.") + FALLBACK;
    result.code = "failed";
  } else if (code == "bad_request") {
    result.error = "The AI server refused the request: " + error.getProperty("message", {}).toString();
    result.code = "bad_request";
  } else {
    result.error = "The AI server failed (" + juce::String(response.status) + ")." + FALLBACK;
    result.code = "failed";
  }
  return result;
}

juce::String AiClient::installId(const juce::File& file) {
  juce::PropertiesFile::Options options;
  options.storageFormat = juce::PropertiesFile::storeAsXML;
  options.millisecondsBeforeSaving = -1;  // 自分で保存する
  juce::PropertiesFile properties(file, options);
  auto id = properties.getValue("installId");
  if (!isInstallId(id)) {
    id = juce::Uuid().toDashedString();
    properties.setValue("installId", id);
    properties.saveIfNeeded();
  }
  return id;
}

juce::File AiClient::defaultInstallIdFile() {
  return sana_gui::EditorSettings::defaultFile().getSiblingFile("ai.settings");
}
