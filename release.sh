#!/bin/sh
# GitHub Actions でビルド・検証し、ドラフトリリースを作成する（ローカルビルドは不要）
# usage: ./release.sh v2.1.0 [ref]
set -eu
if [ $# -lt 1 ]; then
    echo "usage: $0 <tag e.g. v2.1.0> [git ref, default: current branch]" >&2
    exit 1
fi
tag=$1
ref=${2:-$(git rev-parse --abbrev-ref HEAD)}
gh workflow run build.yml --ref "$ref" -f release_tag="$tag"
echo "dispatched: build.yml ref=$ref tag=$tag (draft release will appear after CI succeeds)"
echo "watch: gh run watch \$(gh run list --workflow=build.yml --limit 1 --json databaseId --jq '.[0].databaseId')"
