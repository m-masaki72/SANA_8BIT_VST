// `npm run eval` 用（本物の Claude API を呼ぶ。通常の `npm test` には含めない）
import { defineConfig, mergeConfig } from "vitest/config";

import base from "./vitest.config";

const config = mergeConfig(base, defineConfig({ test: { testTimeout: 60 * 60 * 1000 } }));
// mergeConfig は配列をつなぐので include だけは置き換える
config.test = { ...config.test, include: ["eval/**/*.eval.ts"] };

export default config;
