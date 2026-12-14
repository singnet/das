#!/usr/bin/env bash
# Sync only the content-addressed Bazel caches. The Bazel install and
# output_user_root stay on the runner disk.
set -euo pipefail

ACTION="${1:-}"
LOCAL_CACHE_ROOT="${HOME}/.cache/das"
REMOTE_CACHE_ROOT="${S3_CACHE_AMD64:?S3_CACHE_AMD64 is required}"
REMOTE_CACHE_ROOT="${REMOTE_CACHE_ROOT}${GITHUB_ACTOR:?GITHUB_ACTOR is required}"

sync_cache() {
  local status=0
  aws s3 sync "$@" --only-show-errors --no-follow-symlinks || status=$?
  if [[ "${status}" -ne 0 && "${status}" -ne 2 ]]; then
    exit "${status}"
  fi
}

sync_dir() {
  local name="$1"
  local local_dir="${LOCAL_CACHE_ROOT}/${name}"
  local remote_dir="${REMOTE_CACHE_ROOT}/${name}"

  case "${ACTION}" in
    RETRIEVE)
      mkdir -p "${local_dir}"
      echo "[INFO] Retrieving remote directories..."
      sync_cache "${remote_dir}/" "${local_dir}/"
      ;;
    STORE)
      if [[ ! -d "${local_dir}" ]]; then
        echo "[INFO] ${local_dir} does not exist. Skipping."
        return 0
      fi
      echo "[INFO] Storing from local to remote directory..."
      sync_cache "${local_dir}/" "${remote_dir}/" --size-only
      ;;
  esac
}

case "${ACTION}" in
  RETRIEVE|STORE)
    sync_dir repository
    sync_dir disk
    ;;
  *)
    echo "[ERROR] Usage: $0 RETRIEVE|STORE" >&2
    exit 1
    ;;
esac
