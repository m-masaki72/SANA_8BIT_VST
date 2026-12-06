/*
  ==============================================================================
    AiSignature.h
    SANA AI サーバーへの要求に付ける署名（server/src/signature.ts と同じ）。
    「時刻.本文」の HMAC-SHA256 を、ビルドのときに埋め込んだ合言葉（環境変数 SANA_APP_SECRET）で作る。
    SANA 以外から使いにくくするだけで、本気で解析されたら防げない（回数上限と支出上限が本当の守り）。
    合言葉はソースに書かない（公開リポジトリのため）。埋め込まないビルドは署名を付けない。
  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

#include <array>
#include <cstdint>

namespace AiSignature {

constexpr const char* TIME_HEADER = "X-Sana-Time";
constexpr const char* SIGNATURE_HEADER = "X-Sana-Signature";

std::array<std::uint8_t, 32> sha256(const void* data, size_t size);
std::array<std::uint8_t, 32> hmacSha256(const juce::MemoryBlock& key, const juce::MemoryBlock& message);

// 16 進の署名（小文字 64 文字）。secret は文字列のバイト列をそのまま鍵にする
juce::String sign(const juce::String& secret, juce::int64 time, const juce::String& body);

// ビルドのときに埋め込んだ合言葉（なければ空）
juce::String builtInSecret();

}  // namespace AiSignature
