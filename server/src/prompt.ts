// プロンプトの組み立て。system はプラグインの貼り付け用プロンプトと同じ文（schema/system_prompt.txt、
// Source/AiPrompt.cpp から生成）。user メッセージの形は AiPrompt::userMessage と同じにする。
import SYSTEM_PROMPT from "../../schema/system_prompt.txt";

export { SYSTEM_PROMPT };

export const SCOPES = ["layer1", "layer2", "effects", "layers"] as const;
export type Scope = (typeof SCOPES)[number];

const SCOPE_TEXT: Record<Scope, string> = {
  layer1: "the layer 1 oscillator (oscillators[layer 1])",
  layer2: "the layer 2 oscillator (oscillators[layer 2])",
  effects: "the effects (effects)",
  layers: "the layer mixer, voicing and master (layers)",
};

// 並びはプラグインと同じ（layer1 → layer2 → effects → layers）
export function scopeText(scope: readonly Scope[]): string {
  return SCOPES.filter((s) => scope.includes(s))
    .map((s) => SCOPE_TEXT[s])
    .join(", ");
}

export function userMessage(scope: readonly Scope[], preset: unknown, instruction: string): string {
  return (
    `Change only ${scopeText(scope)}. Anything else is ignored.\n` +
    `\nCurrent sound:\n${JSON.stringify(preset)}\n` +
    `\nRequest:\n${instruction}`
  );
}
