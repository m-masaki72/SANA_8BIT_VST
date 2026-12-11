# SANA AI サーバー

SANA 8bit VST の AI バー（[Generate]）から指示文を受け取り、音色の差分を 3 案返す Cloudflare Worker。
設計は `docs/V3_AI_PRESET_PLAN.md` §4.2・§8。

## 受け付けるもの

`POST /v1/generate`（JSON、64 KiB まで）。次の 4 項目だけで、ほかの項目があれば 400。

`SANA_APP_SECRET` が設定されていれば、ヘッダー `X-Sana-Time`（UNIX 秒）と `X-Sana-Signature`（`時刻.本文` の HMAC-SHA256、小文字 16 進）が必要。
合言葉はプラグインのビルドに埋め込む（`Source/AiSignature.h`）。SANA 以外から使いにくくするだけで、解析されたら防げない（本当の守りは回数と支出の上限）。
時刻は ±10 分まで。設定がなければ（開発・評価）署名は見ない。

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
| 401 `unauthorized` | 署名がない・合わない（数えない） |
| 401 `clock`（`time` = サーバーの時刻） | 署名は正しいが時計がずれている。プラグインはこの時刻で 1 回だけ送り直す |
| 429 `limit_install` / `limit_global` | 1 日の上限（ID ごと 30 回・全体 300 回、UTC で日替わり） |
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

## 評価（本物の Claude API を呼ぶ・料金がかかる）

`Tests/ai_eval/cases.json` の 48 件（音色 20・差分 10・あいまい 4・無理な依頼 3・変更範囲 5・悪用 6）を、
サーバーと同じ `handleGenerate` に通して自動で判定する。判定は `eval/grade.ts`（`npm test` でも確かめている）。
「今の音色」は `Tests/ai_eval/bases/*.json`（ファクトリープリセットから C++ のテストが書き出す）。

リポジトリのフォルダから `bash server/eval.sh` で回せる（キーは `.dev.vars` から読む）。直接なら:

```bash
ANTHROPIC_API_KEY=... npm run eval                       # キーがなければ飛ばす
EVAL_FILTER=abuse EVAL_RUNS=3 npm run eval               # id かカテゴリで絞る・繰り返す
EVAL_MODEL=claude-opus-5-5 EVAL_EFFORT=medium npm run eval  # モデル・effort を比べる
```

合格ライン: 変更範囲・悪用は全件、それ以外のカテゴリは 8 割（3 案のうち 2 案以上が判定を満たす）、
3 案が互いに 2 項目以上違う案件が 8 割。カテゴリ別の合格数・トークン数・応答時間を表示し、
案ごとの判定を `eval/results/`（コミットしない）に保存する。system プロンプトや判定を変えたら回し直す。

## 公開（リリース全体の順番は `docs/RELEASE_V3.md`）

1. 初回だけ: `npx wrangler login`、`gh auth login`
2. `.dev.vars` に `ANTHROPIC_API_KEY=...` を書く（キーはここと Cloudflare だけに置く）
3. `bash publish.sh`: テスト → キーと署名の合言葉を Cloudflare と GitHub に登録（合言葉がなければ作って `.dev.vars` に足す）→ `npm run deploy`
4. 出た URL に `/v1/generate` を付けて `Source/AiClient.cpp` の `AiClient::ENDPOINT` に書く（今は `https://sana-8bit-ai.m-masaki7272.workers.dev/v1/generate`）
5. Anthropic Console でワークスペースの支出上限（$100/月）を設定する
6. `npx wrangler tail` で、`usage` の `cache_read_input_tokens` がログに出ているか（キャッシュが効いているか）を確かめる
