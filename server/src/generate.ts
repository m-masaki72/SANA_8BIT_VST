// POST /v1/generate の本体（§4.2）。Workers の実行環境に依存しない部分で、テストではモックを差し込む
import Anthropic from "@anthropic-ai/sdk";

import { type LimitVerdict, today } from "./limits";
import { SYSTEM_PROMPT, userMessage } from "./prompt";
import { checkSignature } from "./signature";
import { BODY_MAX_BYTES, checkOutput, checkRequest, type GenerateRequest, OUTPUT_SCHEMA } from "./validate";

// モデル・max_tokens・system はここで固定する（クライアントからは変えられない）
export const MODEL = "claude-sonnet-5-5";
export const MAX_TOKENS = 16000;
// 出力がスキーマに合わないときに頼む回数（最初の 1 回を含む）
export const OUTPUT_ATTEMPTS = 2;
export const LIMIT_MESSAGE = "本日の上限に達しました（JSON 貼り付けは使えます）";

export type StreamParams = Parameters<Anthropic["messages"]["stream"]>[0];
export type CreateMessage = (params: StreamParams) => Promise<Anthropic.Message>;

export interface Limiter {
  consume(installId: string, day: string): Promise<LimitVerdict>;
  refund(installId: string, day: string): Promise<void>;
}

// 記録するのは回数・エラー・トークン数だけ（指示文と音色は記録しない）
export interface LogRecord {
  outcome: string;
  status?: number;
  stopReason?: string | null;
  inputTokens?: number;
  outputTokens?: number;
  cacheReadTokens?: number | null;
  cacheWriteTokens?: number | null;
}

export interface Deps {
  createMessage: CreateMessage;
  limiter: Limiter;
  log?: (record: LogRecord) => void;
  now?: () => Date;
  // 署名の合言葉（`wrangler secret put SANA_APP_SECRET`）。空なら署名を見ない（開発・評価用）
  appSecret?: string;
}

export function streamWith(client: Anthropic): CreateMessage {
  return (params) => client.messages.stream(params).finalMessage();
}

// 応答のスキーマは system に載せ、出力は checkOutput で検証する。
// 構造化出力（output_config.format）は省略できる項目が 24 個までで、このスキーマ（約 80 個）は通らない
export const SYSTEM_TEXT = `${SYSTEM_PROMPT}\n\nResponse schema:\n${JSON.stringify(OUTPUT_SCHEMA)}\n`;

export function buildParams(request: GenerateRequest): StreamParams {
  return {
    model: MODEL,
    max_tokens: MAX_TOKENS,
    // system（プロンプト + スキーマ）だけをキャッシュする（変更範囲・今の音色・指示文は user メッセージ）
    system: [{ type: "text", text: SYSTEM_TEXT, cache_control: { type: "ephemeral", ttl: "1h" } }],
    messages: [{ role: "user", content: userMessage(request.scope, request.preset, request.instruction) }],
    output_config: { effort: "low" },
  };
}

function json(status: number, body: unknown): Response {
  return new Response(JSON.stringify(body), {
    status,
    headers: { "content-type": "application/json; charset=utf-8", "cache-control": "no-store" },
  });
}

function error(status: number, code: string, message: string): Response {
  return json(status, { error: { code, message } });
}

export async function handleGenerate(request: Request, deps: Deps): Promise<Response> {
  const log = deps.log ?? ((record: LogRecord) => console.log(JSON.stringify(record)));
  const declared = Number(request.headers.get("content-length") ?? "0");
  if (declared > BODY_MAX_BYTES) {
    log({ outcome: "too_large" });
    return error(413, "bad_request", "the request is too large");
  }
  const text = await request.text();
  if (new TextEncoder().encode(text).length > BODY_MAX_BYTES) {
    log({ outcome: "too_large" });
    return error(413, "bad_request", "the request is too large");
  }
  if (deps.appSecret) {
    // 署名の合わない要求は数えずに断る（SANA 以外から使いにくくするだけ。signature.ts）
    const nowSeconds = Math.floor((deps.now?.() ?? new Date()).getTime() / 1000);
    const verdict = await checkSignature(deps.appSecret, request.headers, text, nowSeconds);
    if (verdict === "clock") {
      log({ outcome: "clock" });
      return json(401, { error: { code: "clock", message: "the clock of this computer is off", time: nowSeconds } });
    }
    if (verdict !== "ok") {
      log({ outcome: `unsigned_${verdict}` });
      return error(401, "unauthorized", "this client is not allowed");
    }
  }
  let body: unknown;
  try {
    body = JSON.parse(text);
  } catch {
    log({ outcome: "bad_request" });
    return error(400, "bad_request", "the body is not JSON");
  }
  const checked = checkRequest(body);
  if (!checked.ok) {
    log({ outcome: "bad_request" });
    return error(400, "bad_request", checked.message);
  }
  const input = checked.value;

  const day = today(deps.now?.());
  const verdict = await deps.limiter.consume(input.installId, day);
  if (verdict !== "ok") {
    log({ outcome: verdict });
    return error(429, verdict, LIMIT_MESSAGE);
  }

  // 出力がスキーマに合わなければ頼み直す（構造化出力を使わないので、まれに JSON が崩れる）。回数上限は 1 回分だけ数える
  for (let attempt = 1; ; ++attempt) {
    let message: Anthropic.Message;
    try {
      message = await deps.createMessage(buildParams(input));
    } catch (e) {
      // Claude API に届かなかった・断られた分は数えない
      await deps.limiter.refund(input.installId, day);
      const status = e instanceof Anthropic.APIError ? e.status : undefined;
      log({ outcome: "upstream_error", status });
      const busy = status === 429 || status === 529;
      return error(busy ? 503 : 502, busy ? "busy" : "upstream", "the AI service failed");
    }

    const usage = message.usage;
    const record: LogRecord = {
      outcome: "ok",
      stopReason: message.stop_reason,
      inputTokens: usage.input_tokens,
      outputTokens: usage.output_tokens,
      cacheReadTokens: usage.cache_read_input_tokens,
      cacheWriteTokens: usage.cache_creation_input_tokens,
    };
    if (message.stop_reason === "refusal") {
      log({ ...record, outcome: "refused" });
      return error(422, "refused", "the AI refused this request");
    }
    if (message.stop_reason === "max_tokens") {
      log({ ...record, outcome: "max_tokens" });
      return error(502, "incomplete", "the AI's answer was cut off");
    }
    const output = message.content
      .filter((block): block is Anthropic.TextBlock => block.type === "text")
      .map((block) => block.text)
      .join("");
    const result = checkOutput(output);
    if (!result.ok) {
      log({ ...record, outcome: "bad_output" });
      if (attempt < OUTPUT_ATTEMPTS) {
        continue;
      }
      return error(502, "bad_output", result.message);
    }
    log(record);
    return json(200, result.value);
  }
}
