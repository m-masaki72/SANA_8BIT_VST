#!/bin/bash
# GitHub Actions でビルド・検証してドラフトリリースを作り、終わるまで待ってファイルがそろったか確かめる（ローカルビルドは不要）。
# usage: ./release.sh <tag e.g. v3.0.0> [git ref] [--check] [--publish] [--prerelease]
#   --check       CI は出さず、今あるリリースのファイルだけ確かめる
#   --publish     そろっていれば下書きを公開する（--prerelease を付けると先行公開 = Pre-release）
#   MACOS_RUNNER=macos-26-intel ./release.sh ...  macOS のマシンが空かないとき（どちらでも Universal）
# 本文は docs/release_notes/<tag>.md（あれば）。インストーラー（.exe / .pkg）も必ず作る。
set -euo pipefail
cd "$(dirname "$0")"

tag=""
ref=""
check=0
publish=0
prerelease=0
for arg in "$@"; do
  case "$arg" in
    --check) check=1 ;;
    --publish) publish=1 ;;
    --prerelease) prerelease=1 ;;
    -*) echo "unknown option: $arg" >&2; exit 1 ;;
    *) if [ -z "$tag" ]; then tag=$arg; else ref=$arg; fi ;;
  esac
done
if [ -z "$tag" ]; then
  echo "usage: $0 <tag e.g. v3.0.0> [git ref] [--check] [--publish] [--prerelease]" >&2
  exit 1
fi
ref=${ref:-$(git rev-parse --abbrev-ref HEAD)}
version=$(sed -n 's/^project(SANA_8bit_VST VERSION \([0-9.]*\)).*/\1/p' CMakeLists.txt)

if [ $check -eq 0 ]; then
  since=$(date -u +%Y-%m-%dT%H:%M:%SZ)
  gh workflow run build.yml --ref "$ref" -f release_tag="$tag" -f build_installer=true \
    -f macos_runner="${MACOS_RUNNER:-macos-latest}"
  echo "dispatched: build.yml ref=$ref tag=$tag"
  run=""
  for _ in $(seq 1 20); do
    sleep 5
    run=$(gh run list --workflow=build.yml --branch "$ref" --event workflow_dispatch --limit 5 \
      --json databaseId,createdAt --jq "[.[] | select(.createdAt >= \"$since\")][0].databaseId // empty")
    [ -n "$run" ] && break
  done
  [ -n "$run" ] || { echo "run not found"; exit 1; }
  echo "run: $run (waiting; macOS takes ~20 min)"
  while [ "$(gh run view "$run" --json status -q .status)" != "completed" ]; do sleep 30; done
  gh run view "$run" --json conclusion,jobs -q '.conclusion + " | " + ([.jobs[] | .name + ":" + .conclusion] | join(", "))'
  [ "$(gh run view "$run" --json conclusion -q .conclusion)" = "success" ] || { echo "CI failed: gh run view $run --log-failed"; exit 1; }
fi

expected=(
  "SANA_8bit_VST-$version-Windows-x64-Setup.exe"
  "SANA_8bit_VST-Windows-x64.zip"
  "SANA_8bit_VST-$version-macOS-Universal.pkg"
  "SANA_8bit_VST-macOS-Universal.zip"
)
assets=$(gh release view "$tag" --json assets -q '.assets[] | .name + " " + (.size | tostring)')
missing=0
for name in "${expected[@]}"; do
  size=$(echo "$assets" | awk -v n="$name" '$1 == n { print $2 }')
  if [ -z "$size" ] || [ "$size" -lt 1000000 ]; then
    echo "missing or too small: $name"
    missing=1
  else
    echo "ok: $name ($((size / 1048576)) MB)"
  fi
done
[ $missing -eq 0 ] || exit 1

if [ $publish -eq 1 ]; then
  flags=(--draft=false)
  [ $prerelease -eq 1 ] && flags+=(--prerelease)
  gh release edit "$tag" "${flags[@]}" >/dev/null
  echo "published: $(gh release view "$tag" --json url,isPrerelease -q '.url + (if .isPrerelease then " (pre-release)" else "" end)')"
else
  echo "draft: $(gh release view "$tag" --json url -q .url)（公開は $0 $tag --check --publish）"
fi
