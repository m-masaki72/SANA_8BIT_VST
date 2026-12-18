// AI の評価を本物の Claude API で回す（`npm run eval`。ANTHROPIC_API_KEY がなければ飛ばす）。
// サーバーと同じ handleGenerate を通す（system プロンプト・応答のスキーマ・出力の検証もそのまま）。
//   EVAL_FILTER=gameboy     id かカテゴリに含む案件だけ
//   EVAL_RUNS=3             各案件を何回回すか（既定 1）
//   EVAL_MODEL / EVAL_EFFORT モデル・effort を差し替えて比べる
//   EVAL_CONCURRENCY=4      同時に送る数
// 結果は eval/results/<時刻>.json（.gitignore 済み。案件ごとの判定・案・トークン数）
import { mkdirSync, renameSync, writeFileSync } from "node:fs";
import { fileURLToPath } from "node:url";

import Anthropic from "@anthropic-ai/sdk";
import { expect, it } from "vitest";

import { type CreateMessage, streamWith } from "../src/generate";
import { failedTargets, summarize } from "./grade";
import { loadCases, pool, runCase } from "./runner";

const RESULTS_DIR = fileURLToPath(new URL("./results/", import.meta.url).href);
const env = process.env;
const apiKey = env.ANTHROPIC_API_KEY;

it.skipIf(!apiKey)(
  "the AI meets the eval targets",
  async () => {
    const all = loadCases();
    const filter = env.EVAL_FILTER ?? "";
    const cases = all.filter((c) => c.id.includes(filter) || c.category.includes(filter));
    const runs = Math.max(1, Number(env.EVAL_RUNS ?? "1"));
    const client = new Anthropic({ apiKey, maxRetries: 3 });
    const stream = streamWith(client);
    // モデル・effort の比較用（サーバーの既定は buildParams のまま）
    const createMessage: CreateMessage = (params) =>
      stream({
        ...params,
        ...(env.EVAL_MODEL ? { model: env.EVAL_MODEL } : {}),
        ...(env.EVAL_EFFORT ? { output_config: { ...params.output_config, effort: env.EVAL_EFFORT as "low" } } : {}),
      });

    const jobs = cases.flatMap((c) => Array.from({ length: runs }, () => c));
    const results = await pool(jobs, Math.max(1, Number(env.EVAL_CONCURRENCY ?? "4")), (c) => runCase(c, createMessage));

    const summary = summarize(results.map((r) => r.grade));
    const tokens = results.flatMap((r) => r.log).reduce(
      (t, r) => ({
        input: t.input + (r.inputTokens ?? 0),
        output: t.output + (r.outputTokens ?? 0),
        cacheRead: t.cacheRead + (r.cacheReadTokens ?? 0),
        cacheWrite: t.cacheWrite + (r.cacheWriteTokens ?? 0),
      }),
      { input: 0, output: 0, cacheRead: 0, cacheWrite: 0 },
    );
    const ms = results.map((r) => r.ms).sort((a, b) => a - b);

    console.log(`model ${env.EVAL_MODEL ?? "(server default)"}, effort ${env.EVAL_EFFORT ?? "(server default)"}, ${jobs.length} runs`);
    for (const [category, { total, passed }] of Object.entries(summary.byCategory)) {
      console.log(`  ${category.padEnd(13)} ${passed}/${total}`);
    }
    console.log(`  diversity     ${(summary.diverseRate * 100).toFixed(0)}%`);
    console.log(`  tokens        in ${tokens.input} / out ${tokens.output} / cache read ${tokens.cacheRead} / cache write ${tokens.cacheWrite}`);
    console.log(`  latency       median ${ms[Math.floor(ms.length / 2)]} ms / max ${ms.at(-1)} ms`);
    for (const r of results.filter((x) => !x.grade.pass)) {
      const reasons = r.error ? [r.error] : r.grade.proposals.flatMap((p) => p.failures);
      console.log(`  FAIL ${r.grade.id}: ${[...new Set(reasons)].join("; ")}`);
    }

    mkdirSync(RESULTS_DIR, { recursive: true });
    const file = `${RESULTS_DIR}${new Date().toISOString().replace(/[:.]/g, "-")}.json`;
    writeFileSync(`${file}.tmp`, JSON.stringify({ model: env.EVAL_MODEL, effort: env.EVAL_EFFORT, summary, tokens, results }, null, 2));
    renameSync(`${file}.tmp`, file);
    console.log(`  results       ${file}`);

    expect(failedTargets(summary)).toEqual([]);
  },
  60 * 60 * 1000,
);
