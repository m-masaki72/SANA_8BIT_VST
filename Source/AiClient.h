/*
  ==============================================================================
    AiClient.h
    SANA AI サーバー（server/、§4.2）への送信。通信はバックグラウンドのスレッドで行い、
    結果はメッセージスレッドから take() で受け取る（AI バーがタイマーで見る）。オーディオスレッドは触らない。
    送るもの: 匿名のインストール ID・指示文・変更範囲・今の音色。API キーは持たない。
    ビルドに合言葉が埋め込まれていれば、時刻と署名をヘッダーに付ける（AiSignature.h）。
    サーバーの URL は ENDPOINT の 1 か所だけ（空ならサーバーは未設定で、JSON 貼付へ案内する）。
  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

#include "AiSignature.h"

#include <mutex>
#include <optional>

class AiClient {
 public:
  // サーバーの URL（独自ドメインへ移るときはここだけ変える）
  static const char* const ENDPOINT;
  static constexpr int INSTRUCTION_MAX = 200;  // サーバーと同じ上限
  static constexpr int TIMEOUT_MS = 90000;

  // 通信の生の結果（status 0 = つながらなかった）
  struct Response {
    int status = 0;
    juce::String body;
  };
  // 送信の差し替え（テストのモック用）。url・JSON の本文・追加のヘッダー（改行区切り）を受け取り、応答を返す
  using Transport =
      std::function<Response(const juce::String& url, const juce::String& body, const juce::String& headers)>;

  // 読み取った結果。成功なら json に {"proposals": [...]}、失敗なら error に表示用の文
  struct Result {
    bool ok = false;
    juce::String json;
    juce::String error;
    // 失敗の種類（キャラクターの反応用）: "network" / "limit" / "refused" / "bad_request" / "failed"
    juce::String code;
  };

  // secret: 署名の合言葉（既定はビルドに埋め込んだもの。空なら署名を付けない）
  explicit AiClient(juce::String endpoint = ENDPOINT, Transport transport = {},
                    juce::String secret = AiSignature::builtInSecret());
  ~AiClient();

  bool configured() const { return _endpoint.isNotEmpty(); }
  bool busy() const;
  // 送信を始める（busy か未設定なら false）
  bool start(const juce::String& body);
  // 届いた結果を 1 度だけ返す（メッセージスレッドから呼ぶ）
  std::optional<Result> take();
  // テスト用: 結果が届くまで待つ
  bool waitForResult(int timeoutMs);

  // 送る本文（サーバーの検証と同じ形）。scope は PresetFormat::Scope の組み合わせ
  static juce::String requestBody(const juce::String& installId, const juce::String& instruction, int scope,
                                  const juce::var& preset);
  // 応答を結果にする（状態コードとエラーの code から表示用の文を選ぶ）
  static Result interpret(const Response& response);
  // 署名のヘッダー（secret が空なら Content-Type だけ）
  static juce::String headersFor(const juce::String& secret, juce::int64 time, const juce::String& body);

  // 匿名のインストール ID（初回に作って file に保存する。ホストの状態には入れない）
  static juce::String installId(const juce::File& file);
  static juce::File defaultInstallIdFile();

 private:
  class Worker;
  // 署名して送る。時計がずれていると言われたら、サーバーの時刻で 1 回だけ送り直す
  Response post(const juce::String& body);
  Response send(const juce::String& body, const juce::String& headers);

  juce::String _endpoint;
  Transport _transport;
  juce::String _secret;
  std::unique_ptr<Worker> _worker;

  mutable std::mutex _lock;
  std::optional<Result> _result;
  std::unique_ptr<juce::WebInputStream> _stream;  // 送信中の通信（終了時に止める）
  bool _cancelled = false;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AiClient)
};
