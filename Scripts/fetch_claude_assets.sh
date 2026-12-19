#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT

gh release download claude-v1 --repo Aywen1/ia-unreal-engine --pattern 'Claude_Content_part*.zip' --dir "$tmp"

for archive in "$tmp"/Claude_Content_part*.zip; do
  unzip -q "$archive" -d "$root"
done
