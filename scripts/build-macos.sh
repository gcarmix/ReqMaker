#!/usr/bin/env bash
# Builds, tests and packages ReqMaker.app into dist/ReqMaker-<version>-macos-universal.dmg. Runs only on macOS.
#   QT_DIR=~/Qt/6.4.3/macos scripts/build-macos.sh
# QT_DIR is a Qt 6.4 from qt.io: the last series for macOS 10.15 (Intel) and 11 (Apple silicon). Later ones, and the
# Qt of Homebrew, need a newer macOS; the check below then fails.
# The application gets an ad-hoc signature: it is not notarized by Apple.
set -euo pipefail
cd "$(dirname "$0")/.."
: "${QT_DIR:?Set QT_DIR to the macos folder of a Qt installation from qt.io}"

version=$(sed -n 's/^project(ReqMaker VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt)
output=dist/ReqMaker-$version-macos-universal.dmg
build=build-macos
app=$build/ReqMaker.app

cmake -S . -B $build -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$QT_DIR" \
  -DCMAKE_OSX_ARCHITECTURES="x86_64;arm64" -DCMAKE_OSX_DEPLOYMENT_TARGET=10.15 # the compiler uses 11.0 for arm64
rm -rf "$app" # a bundle that is already packaged cannot be updated
cmake --build $build --parallel
ctest --test-dir $build --output-on-failure -j2

plutil -replace LSMinimumSystemVersion -string 10.15 "$app/Contents/Info.plist"
"$QT_DIR/bin/macdeployqt" "$app"
codesign --force --deep --sign - "$app"

# The package must be complete: signed, for the right processors and macOS, and without references to this computer.
codesign --verify --deep --strict "$app"
lipo "$app/Contents/MacOS/ReqMaker" -verify_arch x86_64 arm64
while IFS= read -r file; do
  for target in x86_64:10.15 arm64:11.0; do
    arch=${target%:*} minimum=${target#*:}
    needs=$(otool -arch $arch -l "$file" | awk '/LC_BUILD_VERSION|LC_VERSION_MIN_MACOSX/ { found = 1 }
                                                found && !value && ($1 == "minos" || $1 == "version") { value = $2 }
                                                END { print value }')
    if [ -z "$needs" ] || [ "$(printf '%s\n' "$needs" $minimum | sort -V | tail -1)" != $minimum ]; then
      echo "$file needs macOS ${needs:-(unknown)} on $arch, not $minimum." >&2
      exit 1
    fi
  done
done < <(find "$app" -type f \( -perm -u+x -o -name '*.dylib' \) -exec sh -c 'file -b "$1" | grep -q Mach-O' _ {} \; -print)
if otool -L "$app/Contents/MacOS/ReqMaker" | tail -n +2 | grep -vE '@executable_path|@rpath|/usr/lib/|/System/|\(architecture'; then
  echo "The application needs the libraries above, which are not part of it." >&2
  exit 1
fi
if otool -l "$app/Contents/MacOS/ReqMaker" | grep -F "path $QT_DIR"; then
  echo "The application still looks for Qt on this computer." >&2
  exit 1
fi
"$app/Contents/MacOS/ReqMaker" examples/water-purification-demo.rmp & pid=$!
sleep 5
kill $pid || { echo "The application does not start." >&2; exit 1; }
wait $pid || true
codesign --verify --deep --strict "$app" # running it must not have changed it

staging=$(mktemp -d)
trap 'rm -rf "$staging"' EXIT
cp -R "$app" "$staging/"
cp -R examples "$staging/Examples"
ln -s /Applications "$staging/Applications"
mkdir -p dist
for attempt in 1 2 3; do # hdiutil sometimes reports "Resource busy"
  hdiutil create -volname ReqMaker -srcfolder "$staging" -format UDZO -ov "$output" && break
  [ $attempt -lt 3 ] || exit 1
  sleep 5
done
echo "Created $output"
