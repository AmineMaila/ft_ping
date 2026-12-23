#!/usr/bin/env bash
# Usage: ./run.sh [path/to/ft_ping_project]   (default: current directory)
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
PROJECT_DIR="$(cd "${1:-.}" && pwd)"
IMAGE=ft_ping_env
CONTAINER=ft_ping

if [ ! -f "$PROJECT_DIR/Makefile" ]; then
    echo "No Makefile in $PROJECT_DIR" >&2
    exit 1
fi

# Build the image (cached after the first time); Dockerfile is read from stdin
docker build -t "$IMAGE" - < "$SCRIPT_DIR/Dockerfile"

# Start the container if it is not already running
if [ "$(docker inspect -f '{{.State.Running}}' "$CONTAINER" 2>/dev/null || true)" != "true" ]; then
    docker rm -f "$CONTAINER" >/dev/null 2>&1 || true
    docker run -d --init --name "$CONTAINER" --hostname ft-ping \
        --cap-add=NET_RAW --cap-add=NET_ADMIN --cap-add=SYS_PTRACE \
        "$IMAGE" >/dev/null
fi

# Copy a fresh version of the sources as user dev (host UID/GID are ignored)
docker exec -u root "$CONTAINER" rm -rf /home/dev/project
docker exec "$CONTAINER" mkdir -p /home/dev/project
COPYFILE_DISABLE=1 tar -C "$PROJECT_DIR" --exclude=.git -cf - . |
    docker exec -i "$CONTAINER" tar -xf - --no-same-owner -C /home/dev/project

# Drop host-built objects, compile, then install the binary
docker exec -w /home/dev/project "$CONTAINER" bash -c '
    set -e
    find . -type f \( -name "*.o" -o -name "*.a" \) -delete
    rm -f ft_ping
    make
    sudo install -m 755 ft_ping /usr/local/bin/ft_ping
    cp ft_ping /home/dev/ft_ping
'

echo "Done. Try: sudo ./ft_ping 8.8.8.8"
docker exec -it "$CONTAINER" bash