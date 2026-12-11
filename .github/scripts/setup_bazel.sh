#!/usr/bin/env bash
set -euo pipefail

REPO_ROOT="$(git rev-parse --show-toplevel)"

TMP_DIR="/tmp"
BAZEL_DIR="/opt/bazel"

ASSETS_DIR="${REPO_ROOT}/src/assets"

TOOLCHAIN_CACHE_DIR=""
TOOLCHAIN_VERSION=1
TOOLCHAIN_ASSETS=(
  "hiredis-cluster.tgz"
  "mongo-cxx-driver-r4.1.0.tar.gz"
  "cpp-httplib-0.47.0.zip"
  "utfcpp-4.1.1.zip"
  "libpqxx-7.10.5.tar.gz"
)

while [[ $# -gt 0 ]]; do
  case "$1" in
    --toolchain-cache-dir)
      TOOLCHAIN_CACHE_DIR="${2:-}"
      if [[ -z "${TOOLCHAIN_CACHE_DIR}" ]]; then
        echo "[ERROR] --toolchain-cache-dir requires an s3:// URI. S3_TOOLCHAIN_CACHE_AMD64 is empty."
        exit 1
      fi
      if [[ "${TOOLCHAIN_CACHE_DIR}" != s3://* ]]; then
        echo "[ERROR] --toolchain-cache-dir must be an s3:// URI, got: ${TOOLCHAIN_CACHE_DIR}"
        exit 1
      fi
      shift 2
      ;;
    *)
      echo "[ERROR] Unknown argument: $1"
      exit 1
      ;;
  esac
done

echo "[INFO] Creating ${BAZEL_DIR}..."
sudo mkdir -p "${BAZEL_DIR}"

echo "[INFO] Installing required packages via dnf..."
# The AMI already has curl-minimal. Installing curl conflicts with it.
sudo dnf install -y \
  git gcc gcc-c++ make kernel-headers glibc-devel \
  protobuf-compiler python3 python3-pip \
  cmake unzip util-linux lcov bc \
  libevent-devel openssl-devel pkgconf-pkg-config ncurses-compat-libs libpq-devel

# Installing bazelisk and copying other assets.
echo "[INFO] Installing 3rd-party tools (bazelisk, buildifier)..."

if [[ ! -f "${ASSETS_DIR}/3rd-party.tgz" ]]; then
  echo "[ERROR] ${ASSETS_DIR}/3rd-party.tgz not found."
  exit 1
fi

ARCH="$(uname -m)"
if [[ "${ARCH}" == "aarch64" ]]; then
  ARCH="arm64"
else
  ARCH="amd64"
fi

sudo cp "${ASSETS_DIR}/3rd-party.tgz" "${TMP_DIR}/"
cd "${TMP_DIR}"
tar xzvf 3rd-party.tgz

sudo mv "bazelisk-${ARCH}" "${BAZEL_DIR}/bazelisk"
sudo mv "buildifier-${ARCH}" "${BAZEL_DIR}/buildifier"
sudo chmod +x "${BAZEL_DIR}/"*

TOOLCHAIN_ARCHIVE=""
TOOLCHAIN_OBJECT=""
TOOLCHAIN_CACHE_IS_S3=0
if [[ -n "${TOOLCHAIN_CACHE_DIR}" ]]; then ## Checks this conditional and for check if the declared assets on the list, match the asset files in the assets folder.
  for asset in "${TOOLCHAIN_ASSETS[@]}"; do
    if [[ ! -f "${ASSETS_DIR}/${asset}" ]]; then
      echo "[ERROR] ${ASSETS_DIR}/${asset} not found."
      exit 1
    fi
  done

  TOOLCHAIN_KEY="$(
    {
      echo "v${TOOLCHAIN_VERSION} ${ARCH}"
      (cd "${ASSETS_DIR}" && sha256sum "${TOOLCHAIN_ASSETS[@]}")
    } | sha256sum | cut -d ' ' -f 1
  )"
  TOOLCHAIN_NAME="toolchain-${ARCH}-${TOOLCHAIN_KEY}.tar.gz" ## Creates and declares a name for the toolchain package, with a unique hashed key.

  TOOLCHAIN_CACHE_IS_S3=1
  TOOLCHAIN_OBJECT="${TOOLCHAIN_CACHE_DIR%/}/${TOOLCHAIN_NAME}"
  TOOLCHAIN_ARCHIVE="${TMP_DIR}/${TOOLCHAIN_NAME}"
  if aws s3 ls "${TOOLCHAIN_OBJECT}" >/dev/null 2>&1; then
    echo "[INFO] Downloading prebuilt libraries from ${TOOLCHAIN_OBJECT}..."
    aws s3 cp "${TOOLCHAIN_OBJECT}" "${TOOLCHAIN_ARCHIVE}" --only-show-errors
  fi
fi

if [[ -n "${TOOLCHAIN_ARCHIVE}" && -f "${TOOLCHAIN_ARCHIVE}" ]]; then
  echo "[INFO] Restoring prebuilt libraries from ${TOOLCHAIN_ARCHIVE}..."
  sudo tar xzf "${TOOLCHAIN_ARCHIVE}" -C /usr/local

  printf '%s\n' /usr/local/lib /usr/local/lib64 | sudo tee /etc/ld.so.conf.d/local.conf >/dev/null ## Prints /usr/local/lib and /usr/local/lib64 as valid library paths for 'ld.so' in Amazon Linux
  sudo ldconfig
else
  echo "[INFO] Installing hiredis-cluster (Redis client)..."

  if [[ ! -f "${ASSETS_DIR}/hiredis-cluster.tgz" ]]; then
    echo "[ERROR] ${ASSETS_DIR}/hiredis-cluster.tgz not found."
    exit 1
  fi

  sudo cp "${ASSETS_DIR}/hiredis-cluster.tgz" "${TMP_DIR}/"
  cd "${TMP_DIR}"
  tar xzf hiredis-cluster.tgz
  cd hiredis-cluster

  mkdir -p build
  cd build

  cmake -DCMAKE_BUILD_TYPE=RelWithDebInfo -DENABLE_SSL=ON ..
  make -j"$(nproc)"
  sudo make install

  printf '%s\n' /usr/local/lib /usr/local/lib64 | sudo tee /etc/ld.so.conf.d/local.conf >/dev/null
  sudo ldconfig

  echo "[INFO] Installing MongoDB C++ driver (mongo-cxx-driver-r4.1.0)..."

  if [[ ! -f "${ASSETS_DIR}/mongo-cxx-driver-r4.1.0.tar.gz" ]]; then
    echo "[ERROR] ${ASSETS_DIR}/mongo-cxx-driver-r4.1.0.tar.gz not found."
    exit 1
  fi

  sudo cp "${ASSETS_DIR}/mongo-cxx-driver-r4.1.0.tar.gz" "${TMP_DIR}/"
  cd "${TMP_DIR}"
  tar xzvf mongo-cxx-driver-r4.1.0.tar.gz

  cd "${TMP_DIR}/mongo-cxx-driver-r4.1.0/build/"
  cmake .. -DCMAKE_BUILD_TYPE=Release -DMONGOCXX_OVERRIDE_DEFAULT_INSTALL_PREFIX=OFF
  cmake --build . -j"$(nproc)"
  sudo cmake --build . --target install

  sudo ln -sf /usr/local/include/bsoncxx/v_noabi/bsoncxx/* /usr/local/include/bsoncxx
  sudo ln -sf /usr/local/include/bsoncxx/v_noabi/bsoncxx/third_party/mnmlstc/core/ /usr/local/include/core
  sudo ln -sf /usr/local/include/mongocxx/v_noabi/mongocxx/* /usr/local/include/mongocxx/
  sudo ldconfig

  echo "[INFO] Installing cpp-httplib..."

  if [[ ! -f "${ASSETS_DIR}/cpp-httplib-0.47.0.zip" ]]; then
    echo "[ERROR] ${ASSETS_DIR}/cpp-httplib-0.47.0.zip not found."
    exit 1
  fi

  cp "${ASSETS_DIR}/cpp-httplib-0.47.0.zip" "${TMP_DIR}/"
  cd "${TMP_DIR}"
  unzip -q cpp-httplib-0.47.0.zip
  sudo cp cpp-httplib-0.47.0/httplib.h /usr/local/include/
  rm -rf "${TMP_DIR}/cpp-httplib-0.47.0"*

  echo "[INFO] Installing utfcpp..."

  if [[ ! -f "${ASSETS_DIR}/utfcpp-4.1.1.zip" ]]; then
    echo "[ERROR] ${ASSETS_DIR}/utfcpp-4.1.1.zip not found."
    exit 1
  fi

  cp "${ASSETS_DIR}/utfcpp-4.1.1.zip" "${TMP_DIR}/"
  cd "${TMP_DIR}"
  unzip -q utfcpp-4.1.1.zip
  sudo cp -r utfcpp-4.1.1/source/utf8 /usr/local/include/
  sudo cp utfcpp-4.1.1/source/utf8.h /usr/local/include/
  rm -rf "${TMP_DIR}/utfcpp-4.1.1"*

  echo "[INFO] Installing libpqxx (PostgreSQL C++ client)..."

  if [[ ! -f "${ASSETS_DIR}/libpqxx-7.10.5.tar.gz" ]]; then
    echo "[ERROR] ${ASSETS_DIR}/libpqxx-7.10.5.tar.gz not found."
    exit 1
  fi

  cp "${ASSETS_DIR}/libpqxx-7.10.5.tar.gz" "${TMP_DIR}/"
  cd "${TMP_DIR}"
  tar xzvf libpqxx-7.10.5.tar.gz
  cd libpqxx-7.10.5

  cmake -S . -B build \
      -DCMAKE_BUILD_TYPE=RelWithDebInfo \
      -DCMAKE_POSITION_INDEPENDENT_CODE=ON \
      -DBUILD_TESTING=OFF \
      -DCMAKE_INSTALL_PREFIX=/usr/local

  cmake --build build -j"$(nproc)"

  sudo cmake --install build
  sudo ldconfig

  if [[ -n "${TOOLCHAIN_ARCHIVE}" ]]; then
    echo "[INFO] Saving compiled libraries to ${TOOLCHAIN_ARCHIVE}..."
    lib_dirs=()
    [[ -d /usr/local/lib ]] && lib_dirs+=(lib)
    [[ -d /usr/local/lib64 ]] && lib_dirs+=(lib64)
    sudo tar czf "${TOOLCHAIN_ARCHIVE}.tmp" -C /usr/local bin include "${lib_dirs[@]}"
    sudo chown "$(id -u):$(id -g)" "${TOOLCHAIN_ARCHIVE}.tmp"
    mv "${TOOLCHAIN_ARCHIVE}.tmp" "${TOOLCHAIN_ARCHIVE}"
    if [[ "${TOOLCHAIN_CACHE_IS_S3}" -eq 1 ]]; then
      echo "[INFO] Uploading ${TOOLCHAIN_OBJECT}..."
      aws s3 cp "${TOOLCHAIN_ARCHIVE}" "${TOOLCHAIN_OBJECT}" --only-show-errors
    fi
  fi
fi

if [[ -n "${GITHUB_ENV:-}" ]]; then
  echo "LIBRARY_PATH=/usr/local/lib:/usr/local/lib64" >> "${GITHUB_ENV}"
fi

echo "[INFO] Setup finished."
echo "[INFO] Source directory: ${CODEBUILD_SRC_DIR:-$(pwd)}"
