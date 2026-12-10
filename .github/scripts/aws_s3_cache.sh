#!/usr/bin/env bash
set -euo pipefail

ACTION="${1:-}"
LOCAL="${HOME}/.cache/das"
REMOTE="${S3_CACHE_FOLDER:?S3_CACHE_FOLDER is required}/${GITHUB_ACTOR:?GITHUB_ACTOR is required}"

case "${ACTION}" in
  RETRIEVE)
    mkdir -p "${LOCAL}"
    aws s3 sync "${REMOTE}/" "${LOCAL}/" --only-show-errors || true
    ;;
  STORE)
    aws s3 sync "${LOCAL}/" "${REMOTE}/" --only-show-errors
    ;;
  *)
    echo "[ERROR] Usage: $0 RETRIEVE|STORE" >&2
    exit 1
    ;;
esac