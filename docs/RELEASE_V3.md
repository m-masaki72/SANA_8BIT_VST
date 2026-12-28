# V3 の公開手順

上から順に進める。定型の作業はスクリプトになっていて、Claude に任せてよい（**先生** の印がある所だけ先生の作業）。
スクリプトは Git Bash で、リポジトリのフォルダから実行する。秘密の値は `server/.dev.vars`（git に入らない）に置き、画面には出さない。

| スクリプト | すること |
|---|---|
| `bash server/publish.sh` | サーバーのテスト → `.dev.vars` の API キーと署名の合言葉を Cloudflare と GitHub に登録（合言葉がなければ作る）→ 公開。何度実行してもよい。コードだけなら `--no-secrets` |
| `bash server/eval.sh` | AI の評価（料金がかかる。およそ $0.5/回） |
| `bash scripts/build.sh [ターゲット...]` | 手元でビルド（合言葉があれば署名を埋め込む）。既定はテストと Standalone |
| `bash scripts/test.sh [分類] [--shots 保存先]` | テストだけビルドして回し、失敗と合計だけ出す（`--shots` で GUI の画面 PNG も書く） |
| `bash scripts/standalone.sh [--no-build]` | Standalone を閉じてビルドし直し、開き直す |
| `bash scripts/demo_video.sh [ja\|en]` | 約 1 分の紹介動画を作る（`scripts/demo/narration.py` で解説の字幕と声（日本語は VOICEVOX:四国めたん、エンジンは自動で起動）→ テストアプリで本物の画面の絵と音・場面の記録（AI の答えは `build/demo/answer_<lang>.json` にキャッシュ）→ `scripts/demo/compose.py` でズーム・枠・字幕・声を合わせて `site/media/demo_<lang>.mp4` と表紙。見直し用のコマは `build/demo/chk_<lang>_*.png`） |
| `bash scripts/screenshots.sh` | README と配布ページの画面写真を撮り直す（`ScreenShot/`, `site/media/screen_<lang>.png`） |
| `bash scripts/update.sh golden\|schema\|icon` | 基準データ（ゴールデン / スキーマ / アイコン）を作り直して差分を見せる |
| `bash scripts/pages.sh` | 配布ページ `site/` を gh-pages へ出す（普通のコミット、初回は Pages を有効化） |
| `bash scripts/check.sh` | コミット前の確認（C++ のテスト・clang の警告・サーバーのテスト） |
| `bash scripts/ci.sh [ブランチ] [--installer]` | CI を回して、終わるまで待って結果を出す |
| `./release.sh vX.Y.Z [ref] [--check] [--publish] [--prerelease]` | リリースの下書きを作る（インストーラー込み、4 つの添付を確かめる）。`--check` は作らずに確かめるだけ、`--publish` で公開（`--prerelease` で体験版扱い） |

## 1. PR をマージする

- 重ねて作った #31〜#90 は、`release/v3` ブランチから master への 1 本の PR にまとめた（元の PR は閉じて、そこから参照できる）。
- **先生**: その PR を master へマージする（中身を 1 つに潰さず、履歴を残す「Create a merge commit」がよい）。
- マージしたら master を取ってくる: `git checkout master; git pull`

## 2. AI サーバーを公開する（Cloudflare Workers）

1. **先生**（初回だけ。ブラウザが開く）: `cd server; npx wrangler login`、`gh auth login`
2. **先生**: Anthropic Console で API キーを作り、`server/.dev.vars` に `ANTHROPIC_API_KEY=...` と書く。
   - ワークスペースの支出上限を $100/月にしておく（最後の砦）。
3. `bash server/publish.sh`
   - 最後に出る URL が公開先（今は `https://sana-8bit-ai.m-masaki7272.workers.dev`）。
   - 確かめ: 署名なしで `curl -s -X POST <URL>/v1/generate -H "Content-Type: application/json" -d "{}"` が `unauthorized` を返す（数えられず、料金もかからない）。
4. キーや合言葉を替えるとき: `server/.dev.vars` の行を書き換え（合言葉は行を消せば作り直す）、もう一度 `bash server/publish.sh`。
   - 合言葉を替えたら、古いビルドの [Generate] は使えなくなる。新しいビルドを出す。

## 3. プラグインにサーバーの URL を書く

`Source/AiClient.cpp` の `AiClient::ENDPOINT` に、手順 2 の URL に `/v1/generate` を付けたものを書いてコミットする（済み）。

## 4. 実機で確かめる

1. CI でビルドとテストを回す（20〜30 分）: `bash scripts/ci.sh master --installer`
   - 手元だけで試すなら `bash scripts/build.sh` で `build/SANA_8bit_VST_artefacts/Release/Standalone/SANA_8bit_VST.exe` ができる。
2. Actions のページから成果物（インストーラー）を落として入れる。
3. Standalone と DAW で確かめる:
   - [Generate] で 1 回頼んで、3 案が出て聴き比べ・適用・Undo ができる
   - v2 で保存したプロジェクトが開ける
   - キャラクターの声の大きさ・高さ（Standalone のみ）
4. サーバーのログを見る（Ctrl+C で終わる）: `cd server; npx wrangler tail`
   - `outcome` が `ok` で、2 回目以降は `cacheReadTokens` が 0 でないこと（キャッシュが効いている）。

## 5. リリースする

1. 本文は `docs/release_notes/v3.0.0.md`。[Generate] を出さないまま公開するなら、AI バーの行を直しておく。
2. ドラフトのリリースを作る（ビルドからやり直す。インストーラーもこの中で作られる）: `gh workflow run build.yml --ref master -f build_windows=true -f build_macos=true -f build_installer=true -f release_tag=v3.0.0`
3. GitHub の Releases に下書きができたら、本文と添付ファイル（.exe / .pkg / .zip）を見て「Publish release」を押す。

## 困ったとき

| こうなった | すること |
|---|---|
| [Generate] が「本日の上限」と言う | UTC の 0 時（日本時間 9 時）に戻る。上限は `server/src/limits.ts` の 2 行 |
| [Generate] が失敗する | `npx wrangler tail` でログを見る。`upstream` ならキーか Anthropic 側、`bad_output` が続くならわたくしに |
| 「This build of SANA can't use the AI server」と出る | ログが `unsigned_missing` なら合言葉なしのビルド（GitHub の secret を確かめる）、`unsigned_bad` ならサーバーとビルドの合言葉が違う |
| 合言葉が抜かれたらしい | `server/.dev.vars` の `SANA_APP_SECRET` の行を消して `bash server/publish.sh`、新しいビルドを出す（古いビルドの [Generate] は使えなくなる） |
| macOS のビルドが「not acquired by Runner」で打ち切られる | GitHub の Apple シリコンのマシンの空き不足。`MACOS_RUNNER=macos-26-intel ./release.sh v3.0.0 master` で Intel のマシンを使う（出来上がりは同じ Universal） |
| 費用が心配 | Console の Usage を見る。サーバーを止めるだけなら `npx wrangler delete`（プラグインは Prompt / Paste JSON で使い続けられる） |
| キーを替えたい | `server/.dev.vars` を書き換えて `bash server/publish.sh`。古いキーを Console で無効にする |
