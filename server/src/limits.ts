// 1 日の回数上限（§4.2「使用量を絞る」）。Durable Object の storage で数える（index.ts の Limits が包む）
export const PER_INSTALL_PER_DAY = 100;
export const GLOBAL_PER_DAY = 1000;

export type LimitVerdict = "ok" | "limit_install" | "limit_global";

// Durable Object の storage のうち使う部分（テストでは Map で代用する）
export interface CounterStorage {
  get<T>(key: string): Promise<T | undefined>;
  put<T>(key: string, value: T): Promise<void>;
  deleteAll(): Promise<void>;
}

export function today(now: Date = new Date()): string {
  return now.toISOString().slice(0, 10); // UTC の日付
}

export class DailyLimits {
  constructor(
    private readonly storage: CounterStorage,
    private readonly perInstall = PER_INSTALL_PER_DAY,
    private readonly global = GLOBAL_PER_DAY,
  ) {}

  // 1 回分を使う。上限に達していたら数えずに理由を返す
  async consume(installId: string, day: string): Promise<LimitVerdict> {
    await this.startDay(day);
    const total = (await this.storage.get<number>("global")) ?? 0;
    if (total >= this.global) {
      return "limit_global";
    }
    const key = `id:${installId}`;
    const mine = (await this.storage.get<number>(key)) ?? 0;
    if (mine >= this.perInstall) {
      return "limit_install";
    }
    await this.storage.put("global", total + 1);
    await this.storage.put(key, mine + 1);
    return "ok";
  }

  // Claude API に届かなかった（サーバー側の失敗）ときに 1 回分を戻す
  async refund(installId: string, day: string): Promise<void> {
    if ((await this.storage.get<string>("day")) !== day) {
      return;
    }
    const key = `id:${installId}`;
    const total = (await this.storage.get<number>("global")) ?? 0;
    const mine = (await this.storage.get<number>(key)) ?? 0;
    await this.storage.put("global", Math.max(0, total - 1));
    await this.storage.put(key, Math.max(0, mine - 1));
  }

  // 日が変わったら前の日の回数を消す（ID ごとの記録を残さない）
  private async startDay(day: string): Promise<void> {
    if ((await this.storage.get<string>("day")) !== day) {
      await this.storage.deleteAll();
      await this.storage.put("day", day);
    }
  }
}
