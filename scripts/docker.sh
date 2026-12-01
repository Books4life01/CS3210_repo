#!/bin/sh
#
# Start the xv6 course Docker environment.
#
# This script is the shared Docker entry point for the mini-lab. By default it
# opens an interactive shell in the course xv6 image with the project mounted at
# /xv6. Other scripts can call it with "-- <command>" to run a non-interactive
# build or test command in the same container setup. Keeping Docker setup here
# avoids duplicating image, mount, and working-directory details across scripts.
set -eu

SCRIPT_DIR="$(cd "$(dirname "$0")" > /dev/null 2>&1 && pwd)"
cd "$SCRIPT_DIR/.."
ROOT_DIR="$(pwd)"

IMAGE="${XV6_DOCKER_IMAGE:-cs3210/xv6:latest}"
CONTAINER_NAME="${XV6_CONTAINER_NAME:-xv6}"
MODE="interactive"

usage() {
  cat <<USAGE
Usage: sh ./scripts/docker.sh [--pull] [--attach] [-- COMMAND...]

Options:
  --pull      Pull the configured xv6 Docker image.
  --attach    Attach to the running interactive xv6 container.
  -- COMMAND  Run COMMAND inside the xv6 Docker image and exit.
  -h, --help  Show this help.

Environment:
  XV6_DOCKER_IMAGE    Docker image to use. Default: cs3210/xv6:latest.
  XV6_CONTAINER_NAME  Interactive container name. Default: xv6.
USAGE
}

image_exists() {
  docker image inspect "$IMAGE" > /dev/null 2>&1
}

ensure_image() {
  if ! image_exists; then
    echo "Image $IMAGE not found locally. Pulling from DockerHub..."
    docker pull "$IMAGE"
  fi
}

while [ "$#" -gt 0 ]; do
  case "$1" in
    --pull)
      MODE="pull"
      shift
      ;;
    --attach)
      MODE="attach"
      shift
      ;;
    --)
      MODE="command"
      shift
      break
      ;;
    -h|--help)
      usage
      exit 0
      ;;
    *)
      usage
      exit 1
      ;;
  esac
done

case "$MODE" in
  pull)
    echo "Pulling latest image from DockerHub"
    docker pull "$IMAGE"
    ;;
  attach)
    echo "Attaching to container $CONTAINER_NAME"
    docker exec -it "$CONTAINER_NAME" sh
    ;;
  command)
    ensure_image
    echo "Running command inside Docker image: $IMAGE"
    docker run --rm \
      -e POLICY \
      -e POLICY_ID \
      -e CPUS \
      -e TIMEOUT \
      -e RUN_WAIT \
      -e NO_BUILD \
      -v "$ROOT_DIR:/xv6" \
      -w /xv6 \
      "$IMAGE" \
      "$@"
    ;;
  interactive)
    ensure_image
    echo "Starting xv6 container"
    docker run --rm -it \
      --name="$CONTAINER_NAME" \
      -v "$ROOT_DIR:/xv6" \
      -w /xv6 \
      "$IMAGE"
    ;;
esac
