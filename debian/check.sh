#!/bin/sh
# Builds the Debian package from the files of git, then lintian and the test of the installed program.
# For a throwaway container, as root:  docker run --rm -v "$PWD:/src:ro" debian:testing sh /src/debian/check.sh
set -e
export DEBIAN_FRONTEND=noninteractive
apt-get update -q
apt-get install -y -q --no-install-recommends autopkgtest build-essential ca-certificates devscripts git lintian >/dev/null
git config --global --add safe.directory '*'

version=$(dpkg-parsechangelog -l /src/debian/changelog -S Version | sed 's/-[^-]*$//')
mkdir -p /build && cd /build
git -C /src archive --prefix="calc32-$version/" HEAD . ':!debian' | gzip -n > "calc32_$version.orig.tar.gz"
tar xf "calc32_$version.orig.tar.gz"
git -C /src archive --prefix="calc32-$version/" HEAD debian | tar x
cd "calc32-$version"
apt-get build-dep -y -q --no-install-recommends . >/dev/null
useradd -m builder && chown -R builder /build
su builder -c 'dpkg-buildpackage -us -uc'
cd ..
lintian --allow-root --info --display-info --pedantic --fail-on error,warning --suppress-tags initial-upload-closes-no-bugs ./*.changes
autopkgtest --no-built-binaries ./*.deb ./*.dsc -- null
