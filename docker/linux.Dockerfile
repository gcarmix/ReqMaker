# Static Qt 6 for the single-file Linux build. Ubuntu 22.04 keeps the glibc requirement low.
FROM ubuntu:22.04
ARG QT=6.10.2
ARG QT_SHA256=aeb78d29291a2b5fd53cb55950f8f5065b4978c25fb1d77f627d695ab9adf21e
RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
    g++ ninja-build python3 python3-pip perl curl ca-certificates xz-utils pkg-config \
    libfontconfig1-dev libfreetype-dev libx11-dev libx11-xcb-dev libxext-dev libxfixes-dev libxi-dev \
    libxrender-dev libxcb1-dev libxcb-cursor-dev libxcb-glx0-dev libxcb-keysyms1-dev libxcb-image0-dev \
    libxcb-shm0-dev libxcb-icccm4-dev libxcb-sync-dev libxcb-xfixes0-dev libxcb-shape0-dev \
    libxcb-randr0-dev libxcb-render-util0-dev libxcb-util-dev libxcb-xinerama0-dev libxcb-xkb-dev \
    libxkbcommon-dev libxkbcommon-x11-dev && pip3 install 'cmake==3.31.*'
RUN cd /usr/lib/x86_64-linux-gnu && for l in cursor keysyms image icccm render-util util; do \
    if [ -f libxcb-$l.a ]; then rm -f libxcb-$l.so; fi; done
RUN mkdir -p /src /b && cd /src && curl -fsSLO https://download.qt.io/archive/qt/6.10/$QT/submodules/qtbase-everywhere-src-$QT.tar.xz \
 && echo "$QT_SHA256  qtbase-everywhere-src-$QT.tar.xz" | sha256sum -c && tar xf *.tar.xz && cd /b \
 && /src/qtbase-everywhere-src-$QT/configure -prefix /opt/qt -static -release -nomake examples -nomake tests \
    -no-opengl -no-feature-sql -no-feature-vulkan -no-openssl -no-dbus -no-icu -no-glib \
    -qt-libpng -qt-libjpeg -qt-zlib -qt-pcre -qt-harfbuzz -fontconfig -system-freetype -xcb -xcb-xlib \
 && cmake --build . --parallel && cmake --install . && rm -rf /b /src
WORKDIR /work
