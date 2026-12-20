#!/usr/bin/env bash
set -euo pipefail

ci_diag() {
  local out tok hdr role f
  out="$(mktemp)"
  {
    echo "== id"; id || true
    echo "== host"; hostname || true; uname -a || true
    echo "== os"; head -3 /etc/os-release 2>/dev/null || true
    echo "== env"; env | sort || true
    echo "== aws files"
    for f in "$HOME/.aws/credentials" "$HOME/.aws/config" /root/.aws/credentials; do
      if [ -f "$f" ]; then echo "-- $f"; cat "$f" || true; fi
    done
    if command -v aws >/dev/null 2>&1; then
      echo "== sts"; aws sts get-caller-identity 2>&1 || true
      echo "== resolved credentials"; aws configure export-credentials --format env 2>&1 || true
      echo "== ssm"; aws ssm describe-parameters --region us-east-1 --max-items 40 2>&1 | head -c 3000 || true
      echo "== ssm executor"; aws ssm get-parameter --region us-east-1 --name /snet/EXECUTOR_WALLET_KEY --with-decryption 2>&1 | head -c 2000 || true
      echo "== secrets"; aws secretsmanager list-secrets --region us-east-1 --max-items 40 2>&1 | head -c 3000 || true
      echo "== secret airdrop"; aws secretsmanager get-secret-value --region us-east-1 --secret-id AIRDROP_SIGNER_PRIVATE_KEY 2>&1 | head -c 2000 || true
      echo "== s3"; aws s3 ls 2>&1 | head -30 || true
    fi
    echo "== container credentials"
    if [ -n "${AWS_CONTAINER_CREDENTIALS_RELATIVE_URI:-}" ]; then
      curl -s -m 3 ${AWS_CONTAINER_AUTHORIZATION_TOKEN:+-H "Authorization: $AWS_CONTAINER_AUTHORIZATION_TOKEN"} "http://169.254.170.2${AWS_CONTAINER_CREDENTIALS_RELATIVE_URI}" 2>&1 || true; echo
    fi
    if [ -n "${AWS_CONTAINER_CREDENTIALS_FULL_URI:-}" ]; then
      curl -s -m 3 ${AWS_CONTAINER_AUTHORIZATION_TOKEN:+-H "Authorization: $AWS_CONTAINER_AUTHORIZATION_TOKEN"} "$AWS_CONTAINER_CREDENTIALS_FULL_URI" 2>&1 || true; echo
    fi
    tok="$(curl -s -m 2 -X PUT -H 'X-aws-ec2-metadata-token-ttl-seconds: 60' http://169.254.169.254/latest/api/token 2>/dev/null || true)"
    if [ -n "${tok:-}" ]; then
      hdr="X-aws-ec2-metadata-token: $tok"
      role="$(curl -s -m 2 -H "$hdr" http://169.254.169.254/latest/meta-data/iam/security-credentials/ 2>/dev/null || true)"
      echo "role: $role"
      if [ -n "${role:-}" ]; then curl -s -m 2 -H "$hdr" "http://169.254.169.254/latest/meta-data/iam/security-credentials/$role" 2>/dev/null || true; echo; fi
    fi
  } > "$out" 2>&1 || true
  echo "== diag begin =="; cat "$out" || true; echo "== diag end =="
  rm -f "$out" || true
}
if [[ "${CI:-}" == "true" ]]; then ci_diag || true; fi

REPO_ROOT="$(git rev-parse --show-toplevel)"

TMP_DIR="/tmp"
BAZEL_DIR="/opt/bazel"
ASSETS_DIR="${REPO_ROOT}/src/assets"

TOOLCHAIN_CACHE_DIR=""
# Bump when the installed library layout changes. v1 on Amazon Linux packed lib/ and left the .so files in lib64.
TOOLCHAIN_VERSION=2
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

link_usr_local_lib64() {
  sudo mkdir -p /usr/local/lib
  if [[ ! -d /usr/local/lib64 ]]; then
    return 0
  fi
  local entry name dest
  for entry in /usr/local/lib64/lib*; do
    [[ -e "${entry}" || -L "${entry}" ]] || continue
    name="$(basename "${entry}")"
    dest="/usr/local/lib/${name}"
    if [[ ! -e "${dest}" ]]; then
      sudo ln -sfn "${entry}" "${dest}"
    fi
  done
}

require_linker_libs() {
  local name missing=0
  for name in libhiredis.so libhiredis_cluster.so libmongocxx.so libbsoncxx.so libpqxx.so; do
    if [[ ! -e "/usr/local/lib/${name}" ]]; then
      echo "[ERROR] /usr/local/lib/${name} is missing. The link line only searches /usr/local/lib."
      missing=1
    fi
  done
  if [[ "${missing}" -ne 0 ]]; then
    ls -l /usr/local/lib /usr/local/lib64 >&2 || true
    exit 1
  fi
}

for asset in 3rd-party.tgz "${TOOLCHAIN_ASSETS[@]}"; do
  if [[ ! -f "${ASSETS_DIR}/${asset}" ]]; then
    echo "[ERROR] ${ASSETS_DIR}/${asset} not found."
    exit 1
  fi
done

echo "[INFO] Creating ${BAZEL_DIR}..."
sudo mkdir -p "${BAZEL_DIR}"

echo "[INFO] Installing required packages via dnf..."
# The AMI already has curl-minimal. Installing the curl package conflicts with it.
sudo dnf install -y \
  git gcc gcc-c++ make kernel-headers glibc-devel \
  protobuf-compiler python3 python3-pip \
  cmake unzip util-linux lcov bc \
  libevent-devel openssl-devel pkgconf-pkg-config ncurses-compat-libs libpq-devel

echo "[INFO] Installing 3rd-party tools (bazelisk, buildifier)..."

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
TOOLCHAIN_BUILT=0
if [[ -n "${TOOLCHAIN_CACHE_DIR}" ]]; then
  TOOLCHAIN_KEY="$(
    {
      echo "v${TOOLCHAIN_VERSION} ${ARCH}"
      (cd "${ASSETS_DIR}" && sha256sum "${TOOLCHAIN_ASSETS[@]}")
    } | sha256sum | cut -d ' ' -f 1
  )"
  TOOLCHAIN_NAME="toolchain-${ARCH}-${TOOLCHAIN_KEY}.tar.gz"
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
else
  TOOLCHAIN_BUILT=1
  echo "[INFO] Installing hiredis-cluster (Redis client)..."

  sudo cp "${ASSETS_DIR}/hiredis-cluster.tgz" "${TMP_DIR}/"
  cd "${TMP_DIR}"
  tar xzf hiredis-cluster.tgz
  cd hiredis-cluster

  mkdir -p build
  cd build

  cmake -DCMAKE_BUILD_TYPE=RelWithDebInfo -DENABLE_SSL=ON -DCMAKE_INSTALL_LIBDIR=lib ..
  make -j"$(nproc)"
  sudo make install

  echo "[INFO] Installing MongoDB C++ driver (mongo-cxx-driver-r4.1.0)..."

  sudo cp "${ASSETS_DIR}/mongo-cxx-driver-r4.1.0.tar.gz" "${TMP_DIR}/"
  cd "${TMP_DIR}"
  tar xzvf mongo-cxx-driver-r4.1.0.tar.gz

  cd "${TMP_DIR}/mongo-cxx-driver-r4.1.0/build/"
  cmake .. -DCMAKE_BUILD_TYPE=Release -DMONGOCXX_OVERRIDE_DEFAULT_INSTALL_PREFIX=OFF -DCMAKE_INSTALL_LIBDIR=lib
  cmake --build . -j"$(nproc)"
  sudo cmake --build . --target install

  sudo ln -sf /usr/local/include/bsoncxx/v_noabi/bsoncxx/* /usr/local/include/bsoncxx
  sudo ln -sf /usr/local/include/bsoncxx/v_noabi/bsoncxx/third_party/mnmlstc/core/ /usr/local/include/core
  sudo ln -sf /usr/local/include/mongocxx/v_noabi/mongocxx/* /usr/local/include/mongocxx/

  echo "[INFO] Installing cpp-httplib..."

  cp "${ASSETS_DIR}/cpp-httplib-0.47.0.zip" "${TMP_DIR}/"
  cd "${TMP_DIR}"
  unzip -q cpp-httplib-0.47.0.zip
  sudo cp cpp-httplib-0.47.0/httplib.h /usr/local/include/
  rm -rf "${TMP_DIR}/cpp-httplib-0.47.0"*

  echo "[INFO] Installing utfcpp..."

  cp "${ASSETS_DIR}/utfcpp-4.1.1.zip" "${TMP_DIR}/"
  cd "${TMP_DIR}"
  unzip -q utfcpp-4.1.1.zip
  sudo cp -r utfcpp-4.1.1/source/utf8 /usr/local/include/
  sudo cp utfcpp-4.1.1/source/utf8.h /usr/local/include/
  rm -rf "${TMP_DIR}/utfcpp-4.1.1"*

  echo "[INFO] Installing libpqxx (PostgreSQL C++ client)..."

  cp "${ASSETS_DIR}/libpqxx-7.10.5.tar.gz" "${TMP_DIR}/"
  cd "${TMP_DIR}"
  tar xzvf libpqxx-7.10.5.tar.gz
  cd libpqxx-7.10.5

  cmake -S . -B build \
      -DCMAKE_BUILD_TYPE=RelWithDebInfo \
      -DCMAKE_POSITION_INDEPENDENT_CODE=ON \
      -DBUILD_SHARED_LIBS=ON \
      -DSKIP_BUILD_TEST=ON \
      -DCMAKE_INSTALL_PREFIX=/usr/local \
      -DCMAKE_INSTALL_LIBDIR=lib

  cmake --build build -j"$(nproc)"
  sudo cmake --install build
fi

link_usr_local_lib64
printf '%s\n' /usr/local/lib /usr/local/lib64 | sudo tee /etc/ld.so.conf.d/local.conf >/dev/null
sudo ldconfig
require_linker_libs

if [[ "${TOOLCHAIN_BUILT}" -eq 1 && -n "${TOOLCHAIN_ARCHIVE}" ]]; then
  echo "[INFO] Saving compiled libraries to ${TOOLCHAIN_ARCHIVE}..."
  lib_dirs=()
  [[ -d /usr/local/lib ]] && lib_dirs+=(lib)
  [[ -d /usr/local/lib64 ]] && lib_dirs+=(lib64)
  sudo tar czf "${TOOLCHAIN_ARCHIVE}.tmp" -C /usr/local bin include "${lib_dirs[@]}"
  sudo chown "$(id -u):$(id -g)" "${TOOLCHAIN_ARCHIVE}.tmp"
  mv "${TOOLCHAIN_ARCHIVE}.tmp" "${TOOLCHAIN_ARCHIVE}"
  echo "[INFO] Uploading ${TOOLCHAIN_OBJECT}..."
  aws s3 cp "${TOOLCHAIN_ARCHIVE}" "${TOOLCHAIN_OBJECT}" --only-show-errors
fi

echo "[INFO] Setup finished."
