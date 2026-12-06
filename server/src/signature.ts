// SANA 以外からの要求を面倒にするための署名（本気で解析されたら防げない。回数上限と支出上限が本当の守り）
// プラグインはビルドのときに埋め込んだ合言葉（SANA_APP_SECRET、16 進の文字列）で
// 「時刻.本文」の HMAC-SHA256 を作り、X-Sana-Time・X-Sana-Signature に付けて送る。
// サーバーは署名を確かめ、時刻が前後 SIGNATURE_WINDOW_SECONDS を外れたものは断る（のぞいた要求の使い回しを短くする）

export const TIME_HEADER = "x-sana-time";
export const SIGNATURE_HEADER = "x-sana-signature";
export const SIGNATURE_WINDOW_SECONDS = 600;

export type SignatureVerdict = "ok" | "missing" | "bad" | "clock";

const encoder = new TextEncoder();

function key(secret: string, usage: "sign" | "verify"): Promise<CryptoKey> {
  return crypto.subtle.importKey("raw", encoder.encode(secret), { name: "HMAC", hash: "SHA-256" }, false, [usage]);
}

function hexToBytes(hex: string): Uint8Array {
  const bytes = new Uint8Array(hex.length / 2);
  for (let i = 0; i < bytes.length; ++i) {
    bytes[i] = parseInt(hex.slice(i * 2, i * 2 + 2), 16);
  }
  return bytes;
}

// 署名する文字列（プラグインの AiSignature::sign と同じ）
function signedText(time: string, body: string): Uint8Array {
  return encoder.encode(`${time}.${body}`);
}

export async function sign(secret: string, time: number, body: string): Promise<string> {
  const mac = await crypto.subtle.sign("HMAC", await key(secret, "sign"), signedText(String(time), body));
  return [...new Uint8Array(mac)].map((b) => b.toString(16).padStart(2, "0")).join("");
}

export async function checkSignature(secret: string, headers: Headers, body: string, nowSeconds: number): Promise<SignatureVerdict> {
  const time = headers.get(TIME_HEADER);
  const signature = headers.get(SIGNATURE_HEADER);
  if (time === null || signature === null) {
    return "missing";
  }
  if (!/^\d{1,12}$/.test(time) || !/^[0-9a-f]{64}$/.test(signature)) {
    return "bad";
  }
  // verify は一定時間で比べる
  const valid = await crypto.subtle.verify("HMAC", await key(secret, "verify"), hexToBytes(signature), signedText(time, body));
  if (!valid) {
    return "bad";
  }
  // 署名は正しいが時計がずれている: サーバーの時刻を返し、プラグインは 1 回だけ署名し直す
  return Math.abs(nowSeconds - Number(time)) > SIGNATURE_WINDOW_SECONDS ? "clock" : "ok";
}
