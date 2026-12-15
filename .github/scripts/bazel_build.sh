#!/usr/bin/env bash

set -euo pipefail

detect_host_arch() {
  case "$(uname -m)" in
    x86_64)
      echo "amd64"
      ;;
    aarch64 | arm64)
      echo "arm64"
      ;;
    *)
      uname -m
      ;;
  esac
}

REPO_ROOT="$(git rev-parse --show-toplevel)"
BAZEL_WORKSPACE="$REPO_ROOT/src"

HOST_ARCH="$(detect_host_arch)"
ARCH="$HOST_ARCH"

TMP_ARGS=()
for arg in "$@"; do
  case "$arg" in
    --arch=*)
      ARCH="${arg#--arch=}"
      ;;
    *)
      TMP_ARGS+=("$arg")
      ;;
  esac
done
set -- "${TMP_ARGS[@]}"

BAZELISK_CMD=${BAZELISK_CMD:-/opt/bazel/bazelisk}

cd "$BAZEL_WORKSPACE"

if [ ! -x "$BAZELISK_CMD" ]; then
  echo "[ERROR] bazelisk not found or not executable at: $BAZELISK_CMD"
  exit 1
fi

BIN_DIR=${BIN_DIR:-"$REPO_ROOT/bin/$ARCH"}
LIB_DIR=${LIB_DIR:-"$REPO_ROOT/lib/$ARCH"}

echo "[INFO] Using ARCH=$ARCH"
echo "[INFO] Using BIN_DIR=$BIN_DIR"
echo "[INFO] Using LIB_DIR=$LIB_DIR"

mkdir -p "$BIN_DIR" "$LIB_DIR"

BAZELISK_BUILD_CMD="${BAZELISK_CMD} build --noshow_progress --strategy=CppCompile=standalone --spawn_strategy=standalone"
[ "${BAZEL_JOBS:-x}" != "x" ] && BAZELISK_BUILD_CMD="${BAZELISK_BUILD_CMD} --jobs=${BAZEL_JOBS}"
BAZELISK_RUN_CMD="${BAZELISK_CMD} run"

BAZEL_BINARY_TARGETS=(
  "//:ci_binaries"
)

BAZEL_BINARY_OUTPUTS=(
  "bazel-bin/word_query"
  "bazel-bin/word_query_evolution"
  "bazel-bin/attention_broker_service"
  "bazel-bin/attention_broker_client"
  "bazel-bin/db_loader"
  "bazel-bin/busnode"
  "bazel-bin/busclient"
  "bazel-bin/database_adapter"
  "bazel-bin/authorization_admin"
)

BAZEL_LIB_OUTPUTS=(
  "bazel-bin/hyperon_das.so"
)

BUILD_BINARIES=false
BUILD_WHEELS=false

ARGS=()
for arg in "$@"; do
  case "$arg" in
    --binaries)
      BUILD_BINARIES=true
      ;;
    --wheels)
      BUILD_WHEELS=true
      ;;
    *)
      ARGS+=("$arg")
      ;;
  esac
done

set -- "${ARGS[@]}"

if [ "$BUILD_BINARIES" = false ] && [ "$BUILD_WHEELS" = false ]; then
  BUILD_BINARIES=true
  BUILD_WHEELS=true
fi

BUILD_TARGETS=()

if [ "$BUILD_BINARIES" = true ]; then
  BUILD_TARGETS+=("${BAZEL_BINARY_TARGETS[@]}")
fi

if [ "$BUILD_WHEELS" = true ]; then
  echo "[INFO] Running bazelisk to update Python client requirements..."
  $BAZELISK_RUN_CMD //deps:requirements_python_client.update
fi

if [ "${#BUILD_TARGETS[@]}" -eq 0 ]; then
  echo "[INFO] No Bazel targets to build. Exiting."
  exit 0
fi

echo "[INFO] Building Bazel targets:"
for t in "${BUILD_TARGETS[@]}"; do
  echo "  - $t"
done

$BAZELISK_BUILD_CMD "${BUILD_TARGETS[@]}" "$@"

if [ "$BUILD_BINARIES" = true ]; then
  echo "[INFO] Moving binaries to $BIN_DIR..."
  for bin in "${BAZEL_BINARY_OUTPUTS[@]}"; do
    if [ -f "$bin" ]; then
      mv "$bin" "$BIN_DIR"
      echo "  -> moved $(basename "$bin")"
    else
      echo "[WARN] Binary not found, skipping: $bin"
    fi
  done

  echo "[INFO] Moving libraries to $LIB_DIR..."
  for lib in "${BAZEL_LIB_OUTPUTS[@]}"; do
    if [ -f "$lib" ]; then
      mv "$lib" "$LIB_DIR"
      echo "  -> moved $(basename "$lib")"
    else
      echo "[WARN] Library not found, skipping: $lib"
    fi
  done
fi

echo "[INFO] Copying shared library dependencies into $LIB_DIR..."

is_baseline_lib() {
  case "$1" in
    linux-vdso.so.1|libc.so.6|libm.so.6|libdl.so.2|libpthread.so.0|librt.so.1|libresolv.so.2|libutil.so.1|libgcc_s.so.1|libstdc++.so.6|ld-linux-*.so.*)
      return 0
      ;;
  esac
  return 1
}

declare -A SEEN_SHARED_DEPS=()
pending=()
while IFS= read -r dep_file; do
  pending+=("$dep_file")
done < <(find "$BIN_DIR" "$LIB_DIR" -type f 2>/dev/null)

while [ ${#pending[@]} -gt 0 ]; do
  current="${pending[0]}"
  if [ ${#pending[@]} -eq 1 ]; then
    pending=()
  else
    pending=("${pending[@]:1}")
  fi
  if [[ -n "${SEEN_SHARED_DEPS[$current]:-}" ]]; then
    continue
  fi
  SEEN_SHARED_DEPS["$current"]=1
  while IFS= read -r line; do
    libname="${line%% =>*}"
    libname="${libname#"${libname%%[![:space:]]*}"}"
    src="${line#*=> }"
    src="${src%% *}"
    [[ "$src" == /* && -f "$src" ]] || continue
    if is_baseline_lib "$libname"; then
      continue
    fi
    dest="$LIB_DIR/$libname"
    if [[ ! -e "$dest" ]]; then
      cp -L "$src" "$dest"
      echo "  -> copied $libname"
    fi
    pending+=("$dest")
  done < <(ldd "$current" 2>/dev/null | grep '=> /' || true)
done

echo "[INFO] Build finished successfully."
echo "[INFO] Binaries in: $BIN_DIR"
echo "[INFO] Libraries in: $LIB_DIR"

exit 0
