#!/usr/bin/env bash

set -euo pipefail

if [ "$#" -ne 1 ]; then
    echo "Usage: $0 <path-to-deb>" >&2
    exit 2
fi

DEB="$1"
if [ ! -f "$DEB" ]; then
    echo "Debian package not found: $DEB" >&2
    exit 1
fi

dpkg-deb --ctrl-tarfile "$DEB" | tar -tf - | grep -q '^\./postinst$'
dpkg-deb -I "$DEB" | grep -q 'libcap2-bin'
if dpkg-deb -I "$DEB" | grep -q 'libc6-dev'; then
    echo "Debian package should not depend on -dev packages" >&2
    exit 1
fi

TMPDIR=$(mktemp -d)
trap 'rm -rf "${TMPDIR}"' EXIT

dpkg-deb -x "$DEB" "${TMPDIR}"

test -x "${TMPDIR}/usr/sbin/babysharkxml"
test -f "${TMPDIR}/usr/share/babysharkxml/configs/format_ethernet.xml"
test -f "${TMPDIR}/usr/share/babysharkxml/configs/view_l2.xml"
test -f "${TMPDIR}/usr/share/babysharkxml/configs/view_l3.xml"
test -f "${TMPDIR}/usr/share/doc/babysharkxml/help.txt"
if find "${TMPDIR}/usr/share/babysharkxml/configs" -name 'tx_*.xml' \
        -print -quit | grep -q .; then
    echo "Debian package should not install transmit configs" >&2
    exit 1
fi

"${TMPDIR}/usr/sbin/babysharkxml" --version
