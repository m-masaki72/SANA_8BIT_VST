#include "AiSignature.h"

#include <cstring>
#include <string>

namespace {
// SHA-256（FIPS 180-4）
constexpr std::uint32_t K[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};

constexpr std::uint32_t rotr(std::uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }

void compress(std::uint32_t (&h)[8], const std::uint8_t* block) {
  std::uint32_t w[64];
  for (int i = 0; i < 16; ++i) {
    w[i] = (std::uint32_t(block[i * 4]) << 24) | (std::uint32_t(block[i * 4 + 1]) << 16) |
           (std::uint32_t(block[i * 4 + 2]) << 8) | std::uint32_t(block[i * 4 + 3]);
  }
  for (int i = 16; i < 64; ++i) {
    const auto s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
    const auto s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
    w[i] = w[i - 16] + s0 + w[i - 7] + s1;
  }
  auto a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
  for (int i = 0; i < 64; ++i) {
    const auto t1 = hh + (rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25)) + ((e & f) ^ (~e & g)) + K[i] + w[i];
    const auto t2 = (rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
    hh = g;
    g = f;
    f = e;
    e = d + t1;
    d = c;
    c = b;
    b = a;
    a = t1 + t2;
  }
  h[0] += a;
  h[1] += b;
  h[2] += c;
  h[3] += d;
  h[4] += e;
  h[5] += f;
  h[6] += g;
  h[7] += hh;
}

#ifdef SANA_APP_SECRET
// 合言葉はコンパイル時に XOR してから埋め込む（strings で見ただけでは出てこないようにするだけ）
constexpr size_t SECRET_LENGTH = sizeof(SANA_APP_SECRET) - 1;
constexpr char mask(size_t i) { return static_cast<char>((i * 73 + 41) & 0x7f); }
struct Hidden {
  char bytes[SECRET_LENGTH];
};
constexpr Hidden hide(const char (&text)[SECRET_LENGTH + 1]) {
  Hidden hidden{};
  for (size_t i = 0; i < SECRET_LENGTH; ++i) {
    hidden.bytes[i] = static_cast<char>(text[i] ^ mask(i));
  }
  return hidden;
}
constexpr Hidden HIDDEN_SECRET = hide(SANA_APP_SECRET);
#endif
}  // namespace

namespace AiSignature {

std::array<std::uint8_t, 32> sha256(const void* data, size_t size) {
  std::uint32_t h[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
                        0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
  const auto* bytes = static_cast<const std::uint8_t*>(data);
  size_t done = 0;
  for (; done + 64 <= size; done += 64) {
    compress(h, bytes + done);
  }
  // 残り + 0x80 + 0 埋め + 長さ（ビット数、ビッグエンディアン）
  std::uint8_t tail[128] = {};
  const size_t rest = size - done;
  std::memcpy(tail, bytes + done, rest);
  tail[rest] = 0x80;
  const size_t tailSize = rest + 9 <= 64 ? 64 : 128;
  const auto bits = static_cast<std::uint64_t>(size) * 8;
  for (int i = 0; i < 8; ++i) {
    tail[tailSize - 1 - static_cast<size_t>(i)] = static_cast<std::uint8_t>(bits >> (i * 8));
  }
  for (size_t offset = 0; offset < tailSize; offset += 64) {
    compress(h, tail + offset);
  }
  std::array<std::uint8_t, 32> digest{};
  for (size_t i = 0; i < 8; ++i) {
    for (size_t j = 0; j < 4; ++j) {
      digest[i * 4 + j] = static_cast<std::uint8_t>(h[i] >> (24 - j * 8));
    }
  }
  return digest;
}

std::array<std::uint8_t, 32> hmacSha256(const juce::MemoryBlock& key, const juce::MemoryBlock& message) {
  std::uint8_t block[64] = {};
  if (key.getSize() > 64) {
    const auto hashed = sha256(key.getData(), key.getSize());
    std::memcpy(block, hashed.data(), hashed.size());
  } else if (key.getSize() > 0) {
    std::memcpy(block, key.getData(), key.getSize());
  }
  juce::MemoryBlock inner, outer;
  for (auto b : block) {
    const auto i = static_cast<char>(b ^ 0x36);
    const auto o = static_cast<char>(b ^ 0x5c);
    inner.append(&i, 1);
    outer.append(&o, 1);
  }
  inner.append(message.getData(), message.getSize());
  const auto innerHash = sha256(inner.getData(), inner.getSize());
  outer.append(innerHash.data(), innerHash.size());
  return sha256(outer.getData(), outer.getSize());
}

juce::String sign(const juce::String& secret, juce::int64 time, const juce::String& body) {
  const auto keyText = secret.toStdString();
  const auto messageText = (juce::String(time) + "." + body).toStdString();  // UTF-8
  const auto mac = hmacSha256(juce::MemoryBlock(keyText.data(), keyText.size()),
                              juce::MemoryBlock(messageText.data(), messageText.size()));
  return juce::String::toHexString(mac.data(), static_cast<int>(mac.size()), 0);
}

juce::String builtInSecret() {
#ifdef SANA_APP_SECRET
  std::string text(SECRET_LENGTH, '\0');
  for (size_t i = 0; i < SECRET_LENGTH; ++i) {
    text[i] = static_cast<char>(HIDDEN_SECRET.bytes[i] ^ mask(i));
  }
  return juce::String(text);
#else
  return {};
#endif
}

}  // namespace AiSignature
