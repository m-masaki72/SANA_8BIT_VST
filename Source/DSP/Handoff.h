/*
  ==============================================================================

    Handoff.h
    メッセージスレッドで作ったデータを、オーディオスレッドへロックなしで渡す。
    設計は docs/V3_AI_PRESET_PLAN.md §2.6。

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

#include <algorithm>
#include <atomic>
#include <memory>
#include <vector>

// - publish() はメッセージスレッドから。新しいデータへポインタを差し替え、使われなくなった古いデータをここで解放する
// - acquire() はオーディオスレッドから、ブロックの頭で 1 回。返したデータは次の acquire() まで解放されない
// オーディオスレッドではメモリの確保・解放をしない。読む側（acquire）は 1 つのスレッドだけ
template <typename T>
class Handoff {
 public:
  Handoff() { publish(std::make_unique<T>()); }

  void publish(std::unique_ptr<T> data) {
    jassert(data != nullptr);
    const juce::ScopedLock sl(_publishLock);
    _current.store(data.get());
    _retained.push_back(std::move(data));
    collectGarbage();
  }

  const T* acquire() {
    // 使うデータを _inUse に書いてから、それがまだ最新か確かめる。
    // publish 側はその後で _inUse を読むので、使っているデータを解放することはない
    T* p = _current.load();
    for (;;) {
      _inUse.store(p);
      T* again = _current.load();
      if (again == p) {
        return p;
      }
      p = again;
    }
  }

  // 解放待ちの古いデータの数（テスト用）
  size_t retainedCount() const { return _retained.size(); }

 private:
  void collectGarbage() {
    const T* current = _current.load();
    const T* inUse = _inUse.load();
    _retained.erase(std::remove_if(_retained.begin(), _retained.end(),
                                   [&](const std::unique_ptr<T>& t) {
                                     return t.get() != current && t.get() != inUse;
                                   }),
                    _retained.end());
  }

  std::atomic<T*> _current{nullptr};
  std::atomic<T*> _inUse{nullptr};
  std::vector<std::unique_ptr<T>> _retained;  // publish の中（ロック中）だけで触る
  juce::CriticalSection _publishLock;         // publish どうしの保護
};
