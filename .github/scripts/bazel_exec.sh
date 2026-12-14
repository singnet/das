#!/usr/bin/env bash
# CI-only wrapper. Local builds keep using src/scripts/bazel_exec.sh.
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
CACHE_ROOT="${HOME}/.cache/das"

startup=()
command=""
rest=()
for arg in "$@"; do
  if [[ -z "${command}" ]]; then
    case "${arg}" in
      build|test|run|query|fetch|sync|coverage|cquery|aquery|info|clean|shutdown|help|version|license|mobile-install)
        command="${arg}"
        ;;
      *)
        startup+=("${arg}")
        ;;
    esac
  else
    rest+=("${arg}")
  fi
done

if [[ -z "${command}" ]]; then
  echo "[ERROR] No Bazel command in: $*" >&2
  exit 1
fi

exec "${REPO_ROOT}/src/scripts/bazel_exec.sh" \
  "${startup[@]}" \
  "${command}" \
  --repository_cache="${CACHE_ROOT}/repository" \
  --disk_cache="${CACHE_ROOT}/disk" \
  "${rest[@]}"
