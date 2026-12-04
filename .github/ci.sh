#!/usr/bin/env bash
# ============================================================
# CI の入口。ci.yml はこのファイルを実行する（契約: .github/ci.sh）。
# 処理の実体は .github/scripts/ci_libs.sh にある。変更はそちらで行う。
# ============================================================
set -euo pipefail
exec bash "$(dirname "${BASH_SOURCE[0]}")/scripts/ci_libs.sh" "$@"
