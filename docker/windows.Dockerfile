# Cross compiler and static Qt 6 for the single-file Windows build.
FROM debian:trixie
ARG QT=6.10.2
ARG QT_SHA256=aeb78d29291a2b5fd53cb55950f8f5065b4978c25fb1d77f627d695ab9adf21e
RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
    g++ cmake ninja-build python3 perl curl ca-certificates xz-utils \
    g++-mingw-w64-x86-64-posix binutils-mingw-w64-x86-64
RUN printf '%s\n' 'set(CMAKE_SYSTEM_NAME Windows)' 'set(CMAKE_SYSTEM_PROCESSOR x86_64)' \
    'set(CMAKE_C_COMPILER x86_64-w64-mingw32-gcc-posix)' 'set(CMAKE_CXX_COMPILER x86_64-w64-mingw32-g++-posix)' \
    'set(CMAKE_RC_COMPILER x86_64-w64-mingw32-windres)' 'set(CMAKE_FIND_ROOT_PATH /usr/x86_64-w64-mingw32)' \
    'set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)' 'set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)' \
    'set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)' > /mingw.cmake
RUN mkdir -p /src /bh /bt && cd /src && curl -fsSLO https://download.qt.io/archive/qt/6.10/$QT/submodules/qtbase-everywhere-src-$QT.tar.xz \
 && echo "$QT_SHA256  qtbase-everywhere-src-$QT.tar.xz" | sha256sum -c && tar xf *.tar.xz \
 && cd /bh && /src/qtbase-everywhere-src-$QT/configure -prefix /opt/qthost -static -release -nomake examples -nomake tests \
    -no-gui -no-dbus -no-icu -no-glib -no-openssl -no-feature-sql -no-feature-network \
 && cmake --build . --parallel && cmake --install . \
 && cd /bt && /src/qtbase-everywhere-src-$QT/configure -prefix /opt/qt -static -static-runtime -release -nomake examples -nomake tests \
    -qt-host-path /opt/qthost -no-opengl -no-feature-sql -no-feature-vulkan -no-openssl -no-dbus -no-icu \
    -qt-libpng -qt-libjpeg -qt-zlib -qt-pcre -qt-harfbuzz -qt-freetype \
    -- -DCMAKE_TOOLCHAIN_FILE=/mingw.cmake \
 && cmake --build . --parallel && cmake --install . && rm -rf /bh /bt /src
WORKDIR /work
