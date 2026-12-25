# Build image: the oldest glibc and Qt that Kalky supports, plus libqalculate
# (and MPFR/GMP/libxml2) as static libraries, so packages only need Qt.
FROM ubuntu:22.04
ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update && apt-get install -y --no-install-recommends \
    g++ make cmake ninja-build pkg-config curl ca-certificates file git xz-utils rpm dpkg-dev desktop-file-utils \
    python3 python3-mpmath units gettext intltool libtool automake \
    libgmp-dev libmpfr-dev qt6-base-dev qt6-l10n-tools libgl-dev libxkbcommon-dev libqt6svg6-dev qt6-wayland xvfb
ARG XML2=2.13.8
RUN curl -fsSL https://download.gnome.org/sources/libxml2/2.13/libxml2-$XML2.tar.xz | tar xJ -C /tmp \
 && cd /tmp/libxml2-$XML2 && ./configure --prefix=/opt/qalc --disable-shared --enable-static --with-pic \
    --without-python --without-lzma --without-zlib --without-icu --without-iconv --without-http --without-ftp \
 && make -j"$(nproc)" install && rm -rf /tmp/libxml2-*
ARG QALC=5.13.2
ARG QALC_SHA=81af6c54018d5cbc9ce4df5a82c3ffb7b195193d72dcabb904f522b69936f3e6
RUN curl -fsSL -o /tmp/q.tgz https://github.com/Qalculate/libqalculate/releases/download/v$QALC/libqalculate-$QALC.tar.gz \
 && echo "$QALC_SHA  /tmp/q.tgz" | sha256sum -c && tar xzf /tmp/q.tgz -C /tmp && cd /tmp/libqalculate-$QALC \
 && PKG_CONFIG_PATH=/opt/qalc/lib/pkgconfig ./configure --prefix=/opt/qalc --disable-shared --enable-static --with-pic \
    --enable-compiled-definitions --without-libcurl --without-icu --without-gnuplot-call --disable-insecure --disable-textport --disable-nls CXXFLAGS="-O2" \
 && make -j"$(nproc)" install && rm -rf /tmp/libqalculate-* /tmp/q.tgz
ENV PKG_CONFIG_PATH=/opt/qalc/lib/pkgconfig
