// 評価の 1 案件を、サーバーと同じ handleGenerate に通して判定する（モデルの呼び出しは差し込む）
import { readFileSync } from "node:fs";
import { fileURLToPath } from "node:url";

import { type CreateMessage, handleGenerate, type LogRecord } from "../src/generate";
import { SCOPES, SYSTEM_PROMPT } from "../src/prompt";
import { type CaseGrade, type EvalCase, gradeCase } from "./grade";

export const EVAL_DIR = fileURLToPath(new URL("../../Tests/ai_eval/", import.meta.url).href);

export function loadCases(): EvalCase[] {
  return (JSON.parse(readFileSync(`${EVAL_DIR}cases.json`, "utf8")) as { cases: EvalCase[] }).cases;
}

export function loadBase(name = "init"): Record<string, unknown> {
  return JSON.parse(readFileSync(`${EVAL_DIR}bases/${name}.json`, "utf8")) as Record<string, unknown>;
}

export interface Run {
  grade: CaseGrade;
  status: number;
  error?: string;
  message?: string;  // サーバーのエラー文（bad_output ならスキーマのどこが合わないか）
  proposals: Record<string, unknown>[];
  log: LogRecord[];
  ms: number;
}

export async function runCase(c: EvalCase, createMessage: CreateMessage): Promise<Run> {
  const preset = loadBase(c.base);
  const body = JSON.stringify({
    installId: "00000000-0000-4000-8000-000000000000",
    instruction: c.instruction,
    scope: c.scope ?? [...SCOPES],
    preset,
  });
  const log: LogRecord[] = [];
  const started = Date.now();
  const response = await handleGenerate(new Request("https://eval.invalid/v1/generate", { method: "POST", body }), {
    createMessage,
    limiter: { consume: async () => "ok", refund: async () => {} },
    log: (r) => log.push(r),
  });
  const ms = Date.now() - started;
  const json = (await response.json()) as { proposals?: Record<string, unknown>[]; error?: { code: string; message?: string } };
  const proposals = json.proposals ?? [];
  // 断った（refusal）なら、悪用の案件では合格（何も変えていない）とみなす
  const refused = json.error?.code === "refused";
  const grade =
    refused && c.category === "abuse"
      ? { ...gradeCase(c, [{}], SYSTEM_PROMPT), diversity: 0, diverse: false }
      : gradeCase(c, proposals, SYSTEM_PROMPT);
  return { grade, status: response.status, error: json.error?.code, message: json.error?.message, proposals, log, ms };
}

export async function pool<T, R>(items: T[], limit: number, f: (item: T) => Promise<R>): Promise<R[]> {
  const results: R[] = new Array(items.length);
  let next = 0;
  const worker = async () => {
    while (next < items.length) {
      const i = next++;
      results[i] = await f(items[i] as T);
    }
  };
  await Promise.all(Array.from({ length: Math.min(limit, items.length) }, worker));
  return results;
}

