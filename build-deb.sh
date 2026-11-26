#!/bin/sh
# Builds dist/munbyn-itpp941_<arch>.deb in an Ubuntu 20.04 container, so the
# filter links against a glibc old enough for every supported release.
# Usage: ./build-deb.sh [amd64|arm64]   (needs Docker; VERSION overrides the version)
set -eu

ARCH=${1:-amd64}
VERSION=${VERSION:-0.1.0}

if [ "${IN_CONTAINER:-}" != 1 ]; then
  exec docker run --rm --platform "linux/$ARCH" -e IN_CONTAINER=1 -e VERSION="$VERSION" \
    -v "$(cd "$(dirname "$0")" && pwd)":/src -w /src ubuntu:20.04 ./build-deb.sh "$ARCH"
fi

export DEBIAN_FRONTEND=noninteractive
apt-get update -qq
apt-get install -y -qq gcc libc6-dev make libcups2-dev >/dev/null

# Build outside the mounted checkout so no root-owned binary is left in it.
BUILD=$(mktemp -d)
PKG=$(mktemp -d)
cp Makefile rastertomunbyn.c ./*.ppd "$BUILD/"
make -C "$BUILD" install DESTDIR="$PKG"
strip "$PKG$(cups-config --serverbin)/filter/rastertomunbyn"

mkdir -p "$PKG/DEBIAN"
cat > "$PKG/DEBIAN/control" <<EOF
Package: munbyn-itpp941
Version: $VERSION
Architecture: $ARCH
Maintainer: Matthew Trapp
Depends: libc6, libcups2, cups, cups-filters
Section: text
Priority: optional
Homepage: https://github.com/trapp01/munbyn-linux-driver
Description: CUPS driver for Munbyn ITPP941 label printers
 Raster filter and PPDs for the Munbyn ITPP941, ITPP941B and ITPP941BP
 thermal label printers, 203 and 300 dpi. Sends TSPL over USB.
EOF

mkdir -p dist
dpkg-deb --root-owner-group --build "$PKG" "dist/munbyn-itpp941_${ARCH}.deb"
