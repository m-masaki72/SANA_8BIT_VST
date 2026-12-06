# SANA AI サーバー

SANA 8bit VST の AI バー（[Generate]）から指示文を受け取り、音色の差分を 3 案返す Cloudflare Worker。
設計は `docs/V3_AI_PRESET_PLAN.md` §4.2・§8。

## 受け付けるもの

`POST /v1/generate`（JSON、64 KiB まで）。次の 4 項目だけで、ほかの項目があれば 400。

| 項目 | 中身 |
|---|---|
| `installId` | プラグインが初回に作る匿名の ID（小文字の UUID） |
| `instruction` | 指示文（200 文字まで） |
| `scope` | 変更範囲。`layer1` / `layer2` / `effects` / `layers` の組み合わせ |
| `preset` | 今の音色（`schema/preset.schema.json` に合うもの） |

モデル（`claude-sonnet-5-5`）・`max_tokens`・system プロンプト（`schema/system_prompt.txt`）はサーバーで固定。
応答のスキーマ（`schema/response.schema.json`）は system に載せ、出力はサーバーで検証してから返す。
（構造化出力は省略できる項目が 24 個までで、このスキーマ（約 80 個）は通らないため使わない）

| 応答 | 意味 |
|---|---|
| 200 `{"proposals": [...]}` | 最大 3 案（名前 24 字・説明 80 字に切る） |
| 400 / 413 `bad_request` | 入力が不正・大きすぎる（数えない） |
| 429 `limit_install` / `limit_global` | 1 日の上限（ID ごと 100 回・全体 1,000 回、UTC で日替わり） |
| 422 `refused` | AI が断った |
| 502 `upstream` / `incomplete` / `bad_output`、503 `busy` | AI 側の失敗（`upstream` / `busy` は数えない） |

記録するのは結果の種類・トークン数だけ。指示文と音色は保存しない。

## 開発

```bash
cd server
npm ci
npm run typecheck
npm test          # モックの Claude API で動く（API キー不要）
```

system プロンプトとスキーマはプラグインが生成する。変えたら
`SANA_UPDATE_SCHEMA=1 build/SANA_8bit_Tests_artefacts/Release/SANA_8bit_Tests.exe` で書き直してコミットする。

## 公開（先生の作業）

1. `npx wrangler login`
2. `npx wrangler secret put ANTHROPIC_API_KEY`（キーはここだけに置く）
3. `npm run deploy`
4. 出た URL（`https://sana-8bit-ai.<サブドメイン>.workers.dev/v1/generate`）を `Source/AiClient.cpp` の `AiClient::ENDPOINT` に書く
5. Anthropic Console でワークスペースの支出上限（$100/月）を設定する
6. `usage` の `cache_read_input_tokens` がログに出ているか（キャッシュが効いているか）を確かめる
