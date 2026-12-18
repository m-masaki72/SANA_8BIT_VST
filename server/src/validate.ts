// 入力と出力の検証（§4.2「入力を絞る」「出力を絞る」）。スキーマはプラグインが生成してコミットしたもの
import { Validator } from "@cfworker/json-schema";

import presetSchema from "../../schema/preset.schema.json";
import responseSchema from "../../schema/response.schema.json";
import { SCOPES, type Scope } from "./prompt";

export const INSTRUCTION_MAX = 200;
export const BODY_MAX_BYTES = 64 * 1024;
export const PROPOSALS_MAX = 3;
export const NAME_MAX = 24;
export const EXPLANATION_MAX = 80;

const REQUEST_KEYS = ["installId", "instruction", "scope", "preset"] as const;
const INSTALL_ID = /^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$/;

const presetValidator = new Validator(presetSchema as object, "2020-12", false);
const responseValidator = new Validator(responseSchema as object, "2020-12", false);

// system に載せる応答のスキーマ（$schema は外す）
export const OUTPUT_SCHEMA: Record<string, unknown> = (() => {
  const { $schema: _unused, ...rest } = responseSchema as Record<string, unknown>;
  return rest;
})();

export interface GenerateRequest {
  installId: string;
  instruction: string;
  scope: Scope[];
  preset: Record<string, unknown>;
}

export type Checked<T> = { ok: true; value: T } | { ok: false; message: string };

function isObject(value: unknown): value is Record<string, unknown> {
  return typeof value === "object" && value !== null && !Array.isArray(value);
}

function firstError(result: { errors: { instanceLocation: string; error: string }[] }): string {
  const error = result.errors.at(-1);
  return error ? `${error.instanceLocation}: ${error.error}` : "invalid";
}

// 受け付けるのは 4 項目だけ。モデル・system・max_tokens などはクライアントから変えられない
export function checkRequest(body: unknown): Checked<GenerateRequest> {
  if (!isObject(body)) {
    return { ok: false, message: "the body must be a JSON object" };
  }
  const extra = Object.keys(body).filter((key) => !(REQUEST_KEYS as readonly string[]).includes(key));
  if (extra.length > 0) {
    return { ok: false, message: `unknown fields: ${extra.join(", ")}` };
  }
  const { installId, instruction, scope, preset } = body;
  if (typeof installId !== "string" || !INSTALL_ID.test(installId)) {
    return { ok: false, message: "installId must be a lowercase UUID" };
  }
  if (typeof instruction !== "string" || instruction.trim().length === 0) {
    return { ok: false, message: "instruction is empty" };
  }
  if ([...instruction].length > INSTRUCTION_MAX) {
    return { ok: false, message: `instruction is longer than ${INSTRUCTION_MAX} characters` };
  }
  if (
    !Array.isArray(scope) ||
    scope.length === 0 ||
    new Set(scope).size !== scope.length ||
    !scope.every((s) => (SCOPES as readonly unknown[]).includes(s))
  ) {
    return { ok: false, message: `scope must be a non-empty list of ${SCOPES.join(", ")}` };
  }
  if (!isObject(preset)) {
    return { ok: false, message: "preset must be an object" };
  }
  const result = presetValidator.validate(preset);
  if (!result.valid) {
    return { ok: false, message: `preset does not match the schema (${firstError(result)})` };
  }
  return { ok: true, value: { installId, instruction: instruction.trim(), scope: scope as Scope[], preset } };
}

function cut(text: unknown, max: number): unknown {
  return typeof text === "string" ? [...text].slice(0, max).join("") : text;
}

// JSON の前後に文やコードフェンスが付いていても、最初の { から最後の } までを読む
export function extractJson(text: string): string {
  const start = text.indexOf("{");
  const end = text.lastIndexOf("}");
  return start >= 0 && end > start ? text.slice(start, end + 1) : text;
}

// AI の出力を検証する。スキーマに合わなければ拒否し、合えば文字数と案の数を上限で切る
// （スキーマには長さの上限を書かず description に書いているため）
export function checkOutput(text: string): Checked<{ proposals: Record<string, unknown>[] }> {
  let parsed: unknown;
  try {
    parsed = JSON.parse(extractJson(text));
  } catch {
    return { ok: false, message: "the output is not JSON" };
  }
  const result = responseValidator.validate(parsed);
  if (!result.valid || !isObject(parsed) || !Array.isArray(parsed.proposals)) {
    return { ok: false, message: `the output does not match the schema (${firstError(result)})` };
  }
  const proposals = (parsed.proposals as Record<string, unknown>[]).slice(0, PROPOSALS_MAX).map((proposal) => ({
    ...proposal,
    name: cut(proposal.name, NAME_MAX),
    explanation: cut(proposal.explanation, EXPLANATION_MAX),
  }));
  if (proposals.length === 0) {
    return { ok: false, message: "the output has no proposals" };
  }
  return { ok: true, value: { proposals } };
}
