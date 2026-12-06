// SANA AI サーバー（Cloudflare Workers）。POST /v1/generate だけを受け付ける（§4.2）
import Anthropic from "@anthropic-ai/sdk";
import { DurableObject } from "cloudflare:workers";

import { handleGenerate, streamWith } from "./generate";
import { DailyLimits, type LimitVerdict } from "./limits";

export interface Env {
  ANTHROPIC_API_KEY: string; // `wrangler secret put ANTHROPIC_API_KEY` だけに置く
  SANA_APP_SECRET?: string; // 署名の合言葉（`wrangler secret put SANA_APP_SECRET`。プラグインのビルドと同じ値）
  LIMITS: DurableObjectNamespace<Limits>;
}

// 回数はサーバー全体で 1 つの Durable Object が数える（同時の要求でも数え漏れが出ない）
export class Limits extends DurableObject<Env> {
  private readonly limits = new DailyLimits(this.ctx.storage);

  async consume(installId: string, day: string): Promise<LimitVerdict> {
    return this.limits.consume(installId, day);
  }

  async refund(installId: string, day: string): Promise<void> {
    return this.limits.refund(installId, day);
  }
}

export default {
  async fetch(request: Request, env: Env): Promise<Response> {
    const url = new URL(request.url);
    if (url.pathname === "/health" && request.method === "GET") {
      return new Response("ok");
    }
    if (url.pathname !== "/v1/generate") {
      return new Response("not found", { status: 404 });
    }
    if (request.method !== "POST") {
      return new Response("method not allowed", { status: 405, headers: { allow: "POST" } });
    }
    const limits = env.LIMITS.get(env.LIMITS.idFromName("global"));
    const client = new Anthropic({ apiKey: env.ANTHROPIC_API_KEY, maxRetries: 1 });
    return handleGenerate(request, {
      createMessage: streamWith(client),
      limiter: { consume: (id, day) => limits.consume(id, day), refund: (id, day) => limits.refund(id, day) },
      appSecret: env.SANA_APP_SECRET?.trim(), // パイプで登録すると改行が付くことがある
    });
  },
} satisfies ExportedHandler<Env>;
