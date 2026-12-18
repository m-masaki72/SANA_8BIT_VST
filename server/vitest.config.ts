import { readFileSync } from "node:fs";

import { defineConfig } from "vitest/config";

export default defineConfig({
  plugins: [
    {
      // wrangler の Text ルールと同じく、.txt を文字列として読む（Vite の asset 扱いより先に読む）
      name: "text",
      enforce: "pre",
      load(id: string) {
        const path = id.split("?")[0] ?? id;
        return path.endsWith(".txt") ? `export default ${JSON.stringify(readFileSync(path, "utf8"))};` : undefined;
      },
    },
  ],
  test: { include: ["test/**/*.test.ts"] },
});
