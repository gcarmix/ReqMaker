#!/usr/bin/env bash
# Builds one self-contained executable per platform into dist/, using Docker.
#   scripts/build-release.sh            both platforms
#   scripts/build-release.sh linux      only one
# The first run compiles Qt and takes several minutes; Docker caches the result.
set -euo pipefail
cd "$(dirname "$0")/.."

version=$(sed -n 's/^project(ReqMaker VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt)
mkdir -p dist

build() {
  local platform=$1 output=$2 built=$3
  shift 3
  docker build -q -t "reqmaker-build-$platform" - < "docker/$platform.Dockerfile" > /dev/null
  docker run --rm --user "$(id -u):$(id -g)" -e HOME=/tmp -v "$PWD:/work" "reqmaker-build-$platform" sh -ec "
    cmake -S . -B build-$platform -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=/opt/qt $*
    cmake --build build-$platform
    cp build-$platform/$built dist/$output.new
    mv -f dist/$output.new dist/$output" # a rename also works while the old version is running
  echo "Created dist/$output"
}

run() {
  case $1 in
    linux) build linux "ReqMaker-$version-linux-x86_64" reqmaker ;;
    windows) build windows "ReqMaker-$version-windows-x86_64.exe" reqmaker.exe \
               -DCMAKE_TOOLCHAIN_FILE=/mingw.cmake -DQT_HOST_PATH=/opt/qthost -DCMAKE_FIND_ROOT_PATH=/opt/qt ;;
    *) echo "Unknown platform: $1" >&2; return 1 ;;
  esac
}

[ $# -gt 0 ] || set -- linux windows
jobs=()
for platform in "$@"; do
  run "$platform" & jobs+=($!)
done
failed=0
for job in "${jobs[@]}"; do wait "$job" || failed=1; done
exit $failed
