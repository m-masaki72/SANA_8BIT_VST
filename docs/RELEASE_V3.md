# V3 の公開手順（先生の作業）

上から順に進める。コマンドは PowerShell で、リポジトリのフォルダで打つ前提。

## 1. PR をマージする

- #31〜#63 と、このリリース準備の PR を、下のブランチ（#31）から順に master へマージする。
- 重ねて作ったブランチなので、下から 1 つずつマージすれば衝突しない。
- マージしたら master を取ってくる: `git checkout master; git pull`

## 2. AI サーバーを公開する（Cloudflare Workers）

1. 依存を入れる: `cd server; npm ci`
2. Cloudflare にログインする（ブラウザが開く）: `npx wrangler login`
3. 本番用の API キーを Anthropic Console で新しく作る。
   - 評価に使った仮の鍵は使わない（無効にして、`server/.dev.vars` も消す）。
   - ワークスペースの支出上限を $100/月にしておく（最後の砦）。
4. キーをサーバーに登録する（貼り付けを求められる。画面には出ない）: `npx wrangler secret put ANTHROPIC_API_KEY`
5. 署名の合言葉を作って、サーバーと GitHub の両方に登録する（SANA 以外からの要求を断るため。値は画面に出ない）:
   `$b = New-Object byte[] 32; [Security.Cryptography.RandomNumberGenerator]::Create().GetBytes($b); $s = -join ($b | % { $_.ToString('x2') }); $s | npx wrangler secret put SANA_APP_SECRET; gh secret set SANA_APP_SECRET --body $s; Remove-Variable s, b`
   - CI はこの GitHub の secret を使ってビルドに埋め込む。手元でビルドするときは環境変数 `SANA_APP_SECRET` に同じ値を入れてから `cmake -B build`。
6. 公開する: `npm run deploy`
   - 最後に `https://sana-8bit-ai.<サブドメイン>.workers.dev` の形の URL が出る。
7. 動いているか確かめる（数えられず、料金もかからない。署名がないので `unauthorized` が返れば正常）:
   `try { Invoke-RestMethod -Method Post -Uri "https://sana-8bit-ai.<サブドメイン>.workers.dev/v1/generate" -ContentType "application/json" -Body "{}" } catch { $_.ErrorDetails.Message }`
8. `cd ..` でリポジトリに戻る。

## 3. プラグインにサーバーの URL を書く

1. `Source/AiClient.cpp` の `AiClient::ENDPOINT` に、手順 2 で出た URL に `/v1/generate` を付けたものを書く。
   - 例: `const char* const AiClient::ENDPOINT = "https://sana-8bit-ai.xxxx.workers.dev/v1/generate";`
2. コミットして push する: `git commit -am "feat: AI サーバーの URL を設定"; git push`

（わたくしに「URL はこれ」と渡していただければ、ここはこちらでやります）

## 4. 実機で確かめる

1. CI でビルドとテストを回す（20〜30 分）: `gh workflow run build.yml --ref master -f build_windows=true -f build_macos=true -f validate=true -f build_installer=true`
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
| 合言葉が抜かれたらしい | 手順 2-5 で作り直し、新しいビルドを出す（古いビルドの [Generate] は使えなくなる） |
| 費用が心配 | Console の Usage を見る。サーバーを止めるだけなら `npx wrangler delete`（プラグインは Prompt / Paste JSON で使い続けられる） |
| キーを替えたい | 新しいキーで手順 2-4 をもう一度（`deploy` は不要）。古いキーを Console で無効にする |
