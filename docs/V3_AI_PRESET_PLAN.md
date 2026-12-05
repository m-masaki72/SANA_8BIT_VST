# V3 計画: AI プリセット機能（自然言語 → パラメータ一括設定）

ステータス: AI 機能は計画のみ（未実装）。§10 JUCE 8 移行・§11 インストーラー（Windows: Inno Setup / macOS: 署名なし pkg）・警告ゼロ化（CI で `/WX` / `-Werror`）は実装済み／作成 2026-12-05

## 1. ゴール

- 「太いリード」「コーラス向けの柔らかいパッド」「深めのビブラートのベル」などの自然言語から、Claude API がパラメータ一式を生成して一括適用する。
- 既存の音色を起点にした差分指示にも対応する（例:「今の音をもう少し明るく」「リリースを短く」）。
- 適用は Undo 1 回で戻せる。DAW のオートメーションと保存状態を壊さない。

非ゴール（V3 では扱わない）:
- 音声を解析して音色を合わせる機能
- サーバーを自前で用意すること
- 学習・ファインチューニング

## 2. ユーザー体験

1. エディタに「AI」ページ（または OSC ページ上部の 1 行入力欄）を追加する。
2. テキスト入力に加えて、ワンクリックで使えるプリセットチップを並べる。
   - 太いリード / コーラス / ビブラート強め / ベース / アルペジオ / 効果音
3. 「生成」を押すと、非同期でリクエストする（GUI はブロックしない）。生成中はスピナーとキャンセルボタンを出す。
4. 結果は「変更プレビュー」として表示する。
   - 内容は、変更されるパラメータとその前後の値、Claude による短い説明（1〜2 文）。
   - ボタンは「適用」「破棄」「もう一度」。
5. 適用は `UndoManager` の 1 トランザクションにまとめる。直前の状態は「AI 適用前」スロットに自動で保持する。
6. 生成した音色は、名前を付けてユーザープリセット（XML）として保存できる。

## 3. アーキテクチャ

```
EditorGUI ── AiPresetComponent（入力欄・プレビュー）
                │ 要求（文字列 + 現在のパラメータ JSON）
                ▼
        AiPresetService（juce::Thread / ThreadPool、メッセージスレッド外）
                │ HTTPS POST /v1/messages
                ▼
           Claude API ──► 構造化出力（JSON）
                │
                ▼
        PresetPatch（検証・クランプ済みの差分）
                │ MessageManager::callAsync
                ▼
        PresetApplier：パラメータごとに begin/endChangeGesture して書き込み
```

- 新規ファイル: `Source/AI/AiPresetService.{h,cpp}`, `Source/AI/PresetSchema.{h,cpp}`, `Source/AI/PresetApplier.{h,cpp}`, `Source/GUI/AiPresetComponent.{h,cpp}`
  - `CMakeLists.txt` の `PLUGIN_SOURCES` と `.jucer` に追加する。
- オーディオスレッドではネットワーク処理・JSON パース・メモリ確保を一切しない。パラメータの書き込みはメッセージスレッドから既存の AudioParameter 経由で行い、ホストに通知する。

## 4. Claude API 連携

C++ には公式 SDK が無いため、JUCE の `juce::URL` / `WebInputStream` で REST を直接呼ぶ。

- エンドポイント: `POST https://api.anthropic.com/v1/messages`
- ヘッダ:
  - `x-api-key: <ユーザーのキー>`
  - `anthropic-version: 2026-10-21`
  - `content-type: application/json`
- モデル: `claude-opus-5-5`
  - 速度・コストを優先したい場合は、設定で Sonnet / Haiku を選べるようにする。ただし既定は Opus。
- `output_config`:
  - `{"effort": "low", "format": {"type": "json_schema", "schema": <PresetSchema>}}`
  - 音色決めは浅い推論で十分なため、effort は `low` から始め、評価して調整する。
- `max_tokens`: 4000 程度（出力は小さい JSON のみ）。
- `stop_reason` の扱い:
  - `refusal` → 「生成できませんでした」と表示する。
  - `max_tokens` → 再試行を案内する。
  - サーバー側フォールバック（`fallbacks`）を使うかは実装時に再確認する。
- タイムアウトは 60 秒、キャンセル可能にする。HTTP 429/5xx は指数バックオフで最大 2 回まで再試行する。
- プロンプトキャッシュ: system プロンプト（パラメータ仕様と音作りの知識）は固定文にし、`cache_control` を付ける。可変部分（現在値・ユーザー指示）は messages 側に置く。

### system プロンプトに含めるもの（固定）

- 各パラメータの ID・意味・範囲・単位・選択肢。`SynthParameters` から自動生成して、コードとのズレを防ぐ。
- チップチューン音作りの指針。
  - 「太い」: 矩形波 Duty 50%、ユニゾン相当のエコー短め、ローカット OFF
  - 「コーラス／パッド」: Attack 長め、ビブラート浅め・遅め、Release 長め
  - 「リード」: Attack 0、Sustain 高め、ビブラートは遅延付き
- 出力ルール:
  - 変更が必要なパラメータだけを返す。
  - 説明文は日本語 1〜2 文。

### user メッセージ（可変）

- 現在の全パラメータ値（JSON）
- ユーザーの指示文

## 5. 出力スキーマ（PresetPatch）

```json
{
  "type": "object",
  "additionalProperties": false,
  "required": ["name", "explanation", "changes"],
  "properties": {
    "name": {"type": "string"},
    "explanation": {"type": "string"},
    "changes": {
      "type": "array",
      "items": {
        "type": "object",
        "additionalProperties": false,
        "required": ["id", "value"],
        "properties": {
          "id": {"type": "string", "enum": ["OSC_WAVE_TYPE", "VOLUME", "AMPENV_ATTACK", "..."]},
          "value": {"type": ["number", "string", "boolean"]}
        }
      }
    },
    "waveformMemory": {"type": "array", "items": {"type": "integer"}, "minItems": 32, "maxItems": 32},
    "wavePattern": {"type": "array", "items": {"type": "integer"}, "minItems": 16, "maxItems": 16}
  }
}
```

- 対象パラメータ（現行 ID）:
  - オシレーター・エンベロープ: `OSC_WAVE_TYPE`, `VOLUME`, `AMPENV_ATTACK/DECAY/SUSTAIN/RELEASE`, `OSC_COLOR_TYPE`, `COLOR_DURATION`
  - スイープ・ビブラート: `SWEEP_SWITCH`, `SWEEP_TIME`, `VIBRATO_ENABLE/DEPTH/SPEED/ATTACKTIME`
  - ボイシング・ピッチ: `VOICING_TYPE`, `STEP_TIME`, `PITCH_BEND_RANGE`, `PITCH_STANDARD`
  - エコー・フィルタ: `ECHO_ENABLE/DURATION/REPEAT/VOLUMEOFFSET`, `HICUT_ENABLE`, `LOWCUT_ENABLE`
  - パターン: `PATTERN_ENABLE`, `PATTERN_LOOP_ENABLE`, `PATTERN_STEP_TIME`
  - `PROGRAM_INDEX` は対象外にする。
- 選択肢型は「選択肢の文字列」で受け取る。インデックスはバージョン間でずれうるため使わない。
- アプリ側で必ず再検証する。
  - 未知の ID は無視する。
  - 範囲外の値はクランプする。
  - 文字列が選択肢に一致しない場合はその項目を棄却する。
  - 件数の上限を設ける。
  - スキーマ保証があっても、外部入力として扱う。
- 安全策: `VOLUME` には上限（例: 現在値 +6dB 相当まで）を設ける。適用直後の爆音を防ぐため、適用時は短いフェードを入れる。

## 6. API キーの扱い

- ユーザーが自分のキーを設定画面で入力する。
- 保存先は OS の資格情報ストアにする（Windows: Credential Manager、macOS: Keychain）。
- プラグインの状態（DAW プロジェクト）・プリセット XML・ログには絶対に書かない。プロジェクトファイルを共有したときに漏れるのを防ぐため。
- キー未設定時は AI ページに設定導線を出す。機能は完全にオプトインで、オフラインでも従来機能はすべて動く。
- 送信するのは「指示文 + パラメータ値」だけ。送信内容は設定画面で明示する。

## 7. 実装ステップ

| # | 内容 | 完了条件 |
|---|------|----------|
| 1 | `PresetSchema`: パラメータ仕様の JSON 生成と PresetPatch の検証・クランプ | 単体テスト（不正 ID、範囲外、選択肢不一致、空配列） |
| 2 | `PresetApplier`: Undo 1 トランザクション、ジェスチャー付きの書き込み、適用前スナップショット | 適用 → Undo で完全に元へ戻るテスト |
| 3 | `AiPresetService`: HTTP、タイムアウト、キャンセル、再試行、`stop_reason` 処理 | モックレスポンスでのテスト（成功、refusal、429、壊れた JSON） |
| 4 | API キーの保存（Keychain / Credential Manager） | 状態 XML にキーが含まれないことをテストで確認 |
| 5 | `AiPresetComponent`: 入力、チップ、プレビュー、適用・破棄 | Standalone で手動確認 |
| 6 | プロンプト調整と評価セット（下記） | 評価の合格率が目標以上 |
| 7 | ドキュメント（README）・CI（pluginval で AI 無効時も合格） | CI 緑 |

## 8. 評価（プロンプト品質）

- 指示文 30〜50 件の評価セットを `tests/ai_eval/` に置く。
  - 内訳は、音色カテゴリ別、差分指示、曖昧な指示、無茶な指示。
- 自動判定:
  - スキーマ適合
  - 範囲内
  - 期待される傾向。例:「太いリード」→ Attack ≤ 0.01、Sustain ≥ 0.7
- 耳での確認: 生成パッチを Standalone でレンダリングし、目視・試聴チェックリストで確かめる。
- モデルや effort を変えるときは、この評価セットで比較してから既定値を変える。

## 9. リスクと対策

| リスク | 対策 |
|--------|------|
| ネットワーク待ちで DAW が固まる | すべてバックグラウンドスレッド、適用のみ `callAsync` |
| 不正・極端な値で爆音・発振 | 再検証・クランプ、音量上限、適用時フェード |
| API キー漏洩 | OS 資格情報ストアのみ、状態・ログに出さない |
| パラメータ追加時にスキーマが古くなる | system プロンプトとスキーマを `SynthParameters` から自動生成 |
| コスト | effort low、プロンプトキャッシュ、出力を差分のみにする |
| 一部 DAW の通信制限・サンドボックス（macOS AU など） | エラーを明示する。Standalone でも同機能を提供 |
| オフライン・企業環境 | 機能はオプトイン、無効時は UI を隠す設定 |

## 10. JUCE 最新版（8 系）への追従

V3 では、AI 機能の実装前に JUCE を 7.0.14-security から最新の 8 系へ上げる。ネットワークや UI の新規コードを最初から 8 系の API で書くため。

- **ライセンス確認（最初に行う）**
  - JUCE 8 のオープンソース版は AGPLv3（7 系は GPLv3）。
  - 本プロジェクトは GPLv3 なので、AGPLv3 との結合は GPLv3 第 13 条で可能な見込み。配布物の扱いは公式の条文で確認し、README の Licence 欄に追記する。
  - 8 系では、オープンソース版でもスプラッシュ画面が不要になった。
- **API 移行**
  - `Font(float, int)` などの非推奨コンストラクタ → `FontOptions`（`EditorGUI.cpp`, `ComponentUtil.hpp` ほか）
  - `getStringWidth` → `GlyphArrangement` / `TextLayout` 系
  - 非推奨警告をすべて解消し、CI で `/WX`（警告をエラー扱い）を検討する。
- **ビルド・CI**
  - `build.yml` の `JUCE_VERSION`、README、CLAUDE.md の clone コマンドを 8 系の最新タグにそろえる。
  - ローカルの `C:/Users/memen/Desktop/JUCE`（現在 8.0.12）と CI を同じバージョンにする。
- **回帰確認**
  - Windows の Direct2D 描画への切り替えで、スコープや波形メモリの描画が崩れないか確かめる。
  - `SANA_8bit_Tests` 全件、pluginval（strictness 5）、auval を通す。
  - v2.00 で保存した DAW プロジェクトが読み込めることを確かめる（プラグイン ID とステート互換）。
- **進め方**
  - `feature/juce8` ブランチで、JUCE の更新と非推奨 API の置換だけを行う PR にする（音の変化ゼロが条件）。
  - AI 機能はその後に積む。

## 11. インストーラー

いまは zip を配り、VST3 / AU を手作業でフォルダへ置いてもらっている。V3 では各 OS のインストーラーを用意し、置き場所の間違いや、macOS の「開発元を確認できない」警告でつまずかないようにする。

- **Windows（Inno Setup）**
  - VST3 を `C:\Program Files\Common Files\VST3\` に入れる。Standalone は `Program Files\SANA_8bit_VST\` に入れ、スタートメニューにも登録する。
  - 入れる形式をコンポーネントとして選べるようにする（VST3 / Standalone）。アンインストーラーも付ける。
  - x64 のみとし、Win32 は V3 で終了する（必要なら zip で残す）。
  - コード署名（Authenticode）は証明書が用意できてから行う。署名なしだと SmartScreen が警告を出すことを README に書いておく。
- **macOS（pkgbuild + productbuild の .pkg）**
  - VST3 を `/Library/Audio/Plug-Ins/VST3/`、AU を `/Library/Audio/Plug-Ins/Components/`、Standalone を `/Applications/` に入れる。
  - `productbuild --distribution` で、入れる形式を選べるようにする。
  - Developer ID で署名し（Application と Installer の両方）、`notarytool` で公証して `stapler` で添付する。Apple Developer Program（年額）の契約が前提。
  - AU はインストール後に Logic が再スキャンするよう、`killall -9 AudioComponentRegistrar` を postinstall に入れるか検討する。
- **CI 連携**
  - `build.yml` に `build_installer` 入力を追加し、各 OS のビルド成果物からインストーラーを作る。`release_tag` 指定時は draft Release に添付する。
  - 署名用の証明書とパスワード（および公証用の App Store Connect API キー）は GitHub Secrets に置き、ログに出さない。
  - インストーラーのバージョンは `CMakeLists.txt` の `project(... VERSION ...)` から取り、手で二重管理しない。
  - `release.sh` の Windows 部分（未実装）は、CI のインストーラー作成に置き換えて廃止する。
- **確認**
  - 新しい環境へのインストール → DAW での認識 → アンインストールの一連を、Windows / macOS（Intel・Apple Silicon）で行う。
  - v2.00 を手作業で入れてある環境に上書きインストールし、二重認識が起きず、既存プロジェクトがそのまま開けることを確かめる。

## 12. 将来拡張（V3.x）

- 生成履歴とお気に入り
- 「A と B の中間」のようなモーフィング指示
- 波形メモリ（32 サンプル）の描画指示（「のこぎり波っぽく」）
- Wave Pattern（16 ステップ）の自動作成
- 複数候補（3 案）の同時生成と A/B 試聴

## 13. 音源エンジンの再設計（案・合意待ち）

AI プリセットの前に、音作りの仕組みを「ステップで管理する」形にそろえる。AI が出力しやすい（平坦な ID と配列で表せる）ことも設計条件にする。

### 13.1 参考にした製品・資料

- Plogue chipsynth MD / PortaFM / SFC（マニュアル）: ステップシーケンサーをエンベロープにも LFO にも使える。テンポ同期 / ピッチ同期。複数チップの重ね。
- FamiTracker / FamiStudio の Instrument: Volume / Arpeggio / Pitch / Duty のマクロ列。ループ点・リリース点つき。 <http://famitracker.com/wiki/index.php?title=Instruments> / <https://famistudio.org/doc/instruments/>
- AudioThing miniBit: 8 ステップの行シーケンサー、サブオシレーター、フィルタ、ビットクラッシャー、GUI 拡大縮小、ランダマイズ。 <https://www.audiothing.net/instruments/minibit/>
- Plogue chipsounds（ガイド PDF）、Magical 8bit Plug 2、BitBuddy（OSS）
- 比較記事: <https://www.musicradar.com/reviews/plogue-chipsynth-md>, <https://integraudio.com/6-best-chiptune-vst-plugins/>

### 13.2 ステップマクロ（中核）

いまの ADSR（`AmpEnvelope`）、Color Envelope（ハードコードのアルペジオ表）、Wave Pattern（16 ステップ）を、1 つの「マクロ」エンジンにまとめる。

| マクロ行 | 値 | 置き換えるもの |
|---|---|---|
| Volume | 0–15 | ADSR（ADSR モードも残し、マクロ無効時に使う） |
| Arpeggio | 半音（-24〜+24） | Color Envelope のアルペジオ |
| Pitch | セント（相対） | Sweep の一部 |
| Wave / Duty | 波形スロット番号 | Wave Pattern |

- 各行: 長さ（最大 64）、ループ開始・終了、リリース点（ノートオフ後はリリース点以降を再生）。
- 速度: 「1 ステップ = n ms」または「テンポ同期（1/16 など）」。
- データは整数配列にする。AI の出力スキーマ（§5）に `macros.volume: [..]` のように載せやすい。
- 既存の v1/v2 ステートは、読込時に等価なマクロ（または ADSR モード）へ変換する。

### 13.3 レイヤー（2〜4）

- 各レイヤーが「オシレーター + マクロ一式 + デチューン / 音量 / パン」を持つ。1 ノートで全レイヤーを鳴らす。
- 既存のパラメータ群は「レイヤー 1」として ID を維持し、追加レイヤーは `L2_` 接頭辞の新 ID にする（ホストの自動化を壊さない）。
- CPU はボイス数 × レイヤー数で増える。上限 8 ボイス × 4 レイヤーで実測する。

### 13.4 そのほかの候補（優先度順）

1. アルペジエーター（Up / Down / UpDown / Random、テンポ同期）。マクロの Arpeggio と役割が重なるため、和音入力を分解する用途に限定する。
2. GUI の拡大縮小（75〜200%）。`AffineTransform::scale` で全体を拡大し、倍率をステートに保存する。
3. ビットクラッシャー（ビット深度・サンプルレート低下）。後段エフェクトとして 1 個。
4. ランダマイズ（範囲を制限したもの）。AI 生成の失敗時の代替にもなる。
5. サブオシレーター、LFO の追加は、レイヤーとマクロで代用できるため見送る。

### 13.5 先に行う整理（レビュー結果から）

- プリセットの switch 12 件と `initProgram` の既定値の重複を、データ（XML / JSON）に移す。
- `SimpleVoice` の `WaveIndex` と `OSC_WAVE_TYPES`、`ColorEnvelope` の `COLOR_*` と `OSC_COLOR_TYPES` の二重定義をなくす。
- `AmpEnvelope` から MIDI エコー（ECHO 状態）を切り離す。
- `CMyFilter` は使っている LowPass / HighPass だけにする。
- `EditorGUI` のページ切り替えを「ページ = Component」にまとめ、`setVisible` の列挙をなくす（拡大縮小の前提）。
