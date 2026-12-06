#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
# shellcheck disable=SC1091
source /opt/ros/jazzy/setup.bash
cd "$ROOT"
rosdep install --from-paths src -y --ignore-src || true
colcon build --symlink-install "$@"
echo "Build finished. source $ROOT/install/setup.bash"
