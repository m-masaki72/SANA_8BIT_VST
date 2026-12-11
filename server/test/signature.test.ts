// 署名（signature.ts）: プラグインと同じ値になること、署名のない・合わない・時計のずれた要求を数えずに断ること
import Anthropic from "@anthropic-ai/sdk";
import { describe, expect, it } from "vitest";

import { type CreateMessage, handleGenerate, type LogRecord } from "../src/generate";
import { type CounterStorage, DailyLimits } from "../src/limits";
import { checkSignature, SIGNATURE_HEADER, SIGNATURE_WINDOW_SECONDS, sign, TIME_HEADER } from "../src/signature";

const SECRET = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
const NOW = 1796558400; // 2026-12-06T12:00:00Z
// Tests/AiClientTests.cpp と同じ値（ずれたらプラグインとサーバーの署名が合わない）
const VECTOR = { time: NOW, body: '{"instruction": "やわらかいパッド"}', signature: "1abef870dd7b9e32b77e482e3ddb1488181ffdcb55a81b588e0026eb89f20694" };

const BODY = JSON.stringify({
  installId: "0f8fad5b-d9cb-469f-a165-70867728950e",
  instruction: "a soft pad",
  scope: ["effects"],
  preset: { format: "sana-preset", version: 3, name: "Test" },
});
const ANSWER = { proposals: [{ name: "Soft", explanation: "soft", effects: { chorus: { mix: 35 } } }] };

class MapStorage implements CounterStorage {
  readonly map = new Map<string, unknown>();
  async get<T>(key: string) {
    return this.map.get(key) as T | undefined;
  }
  async put<T>(key: string, value: T) {
    this.map.set(key, value);
  }
  async deleteAll() {
    this.map.clear();
  }
}

function setup(appSecret: string | undefined = SECRET) {
  const storage = new MapStorage();
  const logs: LogRecord[] = [];
  let calls = 0;
  const createMessage: CreateMessage = async () => {
    ++calls;
    return {
      id: "msg_test",
      type: "message",
      role: "assistant",
      model: "m",
      content: [{ type: "text", text: JSON.stringify(ANSWER), citations: null }],
      stop_reason: "end_turn",
      stop_sequence: null,
      usage: { input_tokens: 1, output_tokens: 1, cache_read_input_tokens: 0, cache_creation_input_tokens: 0 },
    } as unknown as Anthropic.Message;
  };
  const post = (headers: Record<string, string>, body = BODY) =>
    handleGenerate(
      new Request("https://example.invalid/v1/generate", {
        method: "POST",
        headers: { "content-type": "application/json", ...headers },
        body,
      }),
      {
        createMessage,
        limiter: new DailyLimits(storage),
        log: (r) => logs.push(r),
        now: () => new Date(NOW * 1000),
        appSecret,
      },
    );
  return { post, storage, logs, calls: () => calls };
}

async function signed(time = NOW, body = BODY): Promise<Record<string, string>> {
  return { [TIME_HEADER]: String(time), [SIGNATURE_HEADER]: await sign(SECRET, time, body) };
}

describe("request signature", () => {
  it("matches the plugin's HMAC-SHA256 of time.body", async () => {
    expect(await sign(SECRET, VECTOR.time, VECTOR.body)).toBe(VECTOR.signature);
    const headers = new Headers({ [TIME_HEADER]: String(VECTOR.time), [SIGNATURE_HEADER]: VECTOR.signature });
    expect(await checkSignature(SECRET, headers, VECTOR.body, NOW)).toBe("ok");
  });

  it("accepts a signed request", async () => {
    const { post, calls } = setup();
    expect((await post(await signed())).status).toBe(200);
    expect(calls()).toBe(1);
  });

  it("refuses unsigned, wrongly signed or changed requests without counting them", async () => {
    const { post, storage, calls, logs } = setup();
    const good = await signed();
    const cases: Record<string, string>[] = [
      {},
      { [TIME_HEADER]: String(NOW) },
      { ...good, [SIGNATURE_HEADER]: "0".repeat(64) },
      { ...good, [SIGNATURE_HEADER]: "not hex" },
      { ...good, [TIME_HEADER]: String(NOW + 1) }, // 時刻を書き換えると署名が合わない
      await signed(NOW, BODY.replace("soft", "loud")), // 別の本文の署名
      { ...(await signed()), [TIME_HEADER]: "-1" },
    ];
    for (const headers of cases) {
      const response = await post(headers);
      expect(response.status).toBe(401);
      expect(((await response.json()) as { error: { code: string } }).error.code).toBe("unauthorized");
    }
    expect(calls()).toBe(0);
    expect(storage.map.size).toBe(0);
    expect(logs.every((l) => l.outcome.startsWith("unsigned_"))).toBe(true);
  });

  it("tells the server time when the signature is right but the clock is off", async () => {
    const { post, storage, calls } = setup();
    const ok = await post(await signed(NOW - SIGNATURE_WINDOW_SECONDS));
    expect(ok.status).toBe(200);
    const response = await post(await signed(NOW - SIGNATURE_WINDOW_SECONDS - 1));
    expect(response.status).toBe(401);
    expect(await response.json()).toEqual({ error: { code: "clock", message: "the clock of this computer is off", time: NOW } });
    expect(calls()).toBe(1);
    expect(storage.map.get("global")).toBe(1);
  });

  it("does not look at signatures when no secret is set (development and eval)", async () => {
    const { post } = setup("");
    expect((await post({})).status).toBe(200);
  });
});
