# Builds the portable Linux release. Run from the root of the repository:
#   docker build --platform=linux/amd64 -f packaging/linux/portable/Dockerfile --output type=local,dest=dist .
#
# Debian 12 is used because of its old glibc (2.36), so the program runs on that and anything newer.
# wxWidgets, Boost and Hunspell are linked statically, GTK 3 and curl come from the system.
FROM debian:12-slim AS build
RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential ca-certificates cmake git ninja-build pkg-config \
    libboost1.81-dev libboost-regex1.81-dev libboost-json1.81-dev libhunspell-dev \
    libgtk-3-dev libcurl4-openssl-dev \
  && find /usr/lib -name 'libhunspell*.so' -delete

ARG WX_VERSION=v3.3.4
ARG JOBS=8
RUN git clone --quiet --depth 1 --branch "$WX_VERSION" --recurse-submodules --shallow-submodules \
      https://github.com/wxWidgets/wxWidgets.git /wx \
  && cmake -S /wx -B /wx/out -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/opt/wx \
    -DwxBUILD_SHARED=OFF -DwxBUILD_TOOLKIT=gtk3 -DwxBUILD_PRECOMP=OFF \
    -DwxUSE_REGEX=builtin -DwxUSE_ZLIB=builtin -DwxUSE_EXPAT=builtin \
    -DwxUSE_LIBJPEG=builtin -DwxUSE_LIBPNG=builtin -DwxUSE_LIBTIFF=builtin -DwxUSE_LIBWEBP=builtin \
    -DwxUSE_NANOSVG=builtin -DwxUSE_LIBLZMA=OFF -DwxUSE_LIBSDL=OFF -DwxUSE_LIBMSPACK=OFF \
    -DwxUSE_LIBNOTIFY=OFF -DwxUSE_SPELLCHECK=OFF -DwxUSE_SECRETSTORE=OFF -DwxUSE_OPENGL=OFF \
    -DwxUSE_PRIVATE_FONTS=ON -DwxUSE_WEBVIEW=OFF -DwxUSE_MEDIACTRL=OFF -DwxUSE_STC=OFF -DwxUSE_XTEST=OFF \
  && grep -rqx '#define wxUSE_PRIVATE_FONTS 1' /wx/out/lib/wx/include --include=setup.h \
  && ninja -C /wx/out -j "$JOBS" install \
  && rm -rf /wx

# Each job needs up to 1 GB of memory
ARG JOBS=4
COPY CMakeLists.txt COPYING /src/
COPY cmake /src/cmake
COPY data /src/data
COPY packaging /src/packaging
COPY resource /src/resource
COPY src /src/src
COPY test /src/test
RUN cmake -S /src -B /build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr \
    -DCMAKE_PREFIX_PATH=/opt/wx -DBoost_USE_STATIC_LIBS=ON \
  && ninja -C /build -j "$JOBS" \
  && version=$(sed -n 's/^project(magicseteditor VERSION \([0-9.]*\)).*/\1/p' /src/CMakeLists.txt) \
  && name="proxymaster-$version-linux-x86_64" \
  && DESTDIR=/stage cmake --install /build --strip \
  && mkdir -p /out && mv /stage/usr "/stage/$name" \
  && cp /src/COPYING /src/packaging/linux/portable/install.sh /src/packaging/linux/portable/README.txt "/stage/$name/" \
  && objdump -p "/stage/$name/bin/proxymaster" | grep NEEDED \
  && tar -C /stage --owner=0 --group=0 -czf "/out/$name.tar.gz" "$name" \
  && cd /out && sha256sum "$name.tar.gz" > "$name.tar.gz.sha256"

FROM scratch
COPY --from=build /out/ /
