#!/usr/bin/env bash
# Start Redis and MongoDB for GitHub-hosted unit tests.
# Same containers and ports as src/scripts/test_all_setup.sh, without the
# local build, MORK, Postgres, or attention broker steps.
set -euo pipefail

DAS_REDIS_PORT="${DAS_REDIS_PORT:-40020}"
DAS_MONGODB_PORT="${DAS_MONGODB_PORT:-40021}"
DAS_MONGODB_USERNAME="${DAS_MONGODB_USERNAME:-admin}"
DAS_MONGODB_PASSWORD="${DAS_MONGODB_PASSWORD:-admin}"

REDIS_IMAGE="${REDIS_IMAGE:-redis:7.2.3-alpine}"
MONGODB_IMAGE="${MONGODB_IMAGE:-mongodb/mongodb-community-server:9.0-ubuntu2204}"

REDIS_CONTAINER=db-redis-test-container
MONGO_CONTAINER=db-mongo-test-container

echo "[INFO] Starting Redis on port ${DAS_REDIS_PORT}"
docker rm -f "${REDIS_CONTAINER}" >/dev/null 2>&1 || true
docker run -d \
  --name "${REDIS_CONTAINER}" \
  --network host \
  "${REDIS_IMAGE}" \
  redis-server \
  --port "${DAS_REDIS_PORT}" \
  --appendonly no \
  --save "" \
  --protected-mode no

echo "[INFO] Starting MongoDB on port ${DAS_MONGODB_PORT}"
docker rm -f "${MONGO_CONTAINER}" >/dev/null 2>&1 || true
docker run -d \
  --name "${MONGO_CONTAINER}" \
  --network host \
  -e MONGO_INITDB_ROOT_USERNAME="${DAS_MONGODB_USERNAME}" \
  -e MONGO_INITDB_ROOT_PASSWORD="${DAS_MONGODB_PASSWORD}" \
  "${MONGODB_IMAGE}" \
  mongod --port "${DAS_MONGODB_PORT}" --bind_ip_all

echo "[INFO] Waiting for Redis"
for _ in $(seq 1 30); do
  if docker exec "${REDIS_CONTAINER}" redis-cli -p "${DAS_REDIS_PORT}" ping | grep -q PONG; then
    echo "[INFO] Redis is ready"
    break
  fi
  if [[ "${_}" -eq 30 ]]; then
    echo "[ERROR] Redis did not become ready" >&2
    docker logs "${REDIS_CONTAINER}" >&2 || true
    exit 1
  fi
  sleep 1
done

echo "[INFO] Waiting for MongoDB"
for _ in $(seq 1 60); do
  if docker exec "${MONGO_CONTAINER}" mongosh \
    --quiet \
    --port "${DAS_MONGODB_PORT}" \
    --username "${DAS_MONGODB_USERNAME}" \
    --password "${DAS_MONGODB_PASSWORD}" \
    --authenticationDatabase admin \
    --eval 'db.runCommand({ ping: 1 })' >/dev/null; then
    echo "[INFO] MongoDB is ready"
    exit 0
  fi
  if [[ "${_}" -eq 60 ]]; then
    echo "[ERROR] MongoDB did not become ready" >&2
    docker logs "${MONGO_CONTAINER}" >&2 || true
    exit 1
  fi
  sleep 1
done
