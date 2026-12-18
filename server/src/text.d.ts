// wrangler の Text ルール（wrangler.toml）と vitest のプラグイン（vitest.config.ts）で文字列として読み込む
declare module "*.txt" {
  const text: string;
  export default text;
}
