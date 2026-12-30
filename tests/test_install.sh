#!/bin/bash
# Install and uninstall with different umasks: test_install.sh <cmake> <build directory> <source directory>
# Installs into a temporary directory; leaves the manifest of the real installation alone.
set -u
CMAKE=$1 BUILD=$2 SRC=$3; T=$(mktemp -d); trap 'chmod -R u+rwx "$T"; rm -rf "$T"' EXIT
M=$BUILD/install_manifest_Unspecified.txt
fail() { echo "ERROR: $*"; exit 1; }
put()  { (umask "$1"; DESTDIR=$T/$1 "$CMAKE" --install "$BUILD" --component Unspecified --prefix /usr/local); }
drop() { DESTDIR=$T/$1 "$CMAKE" -DMANIFEST="$M" -P "$SRC/uninstall.cmake"; }

for u in 022 027 077; do
    mkdir -m 755 "$T/$u"
    put $u >/dev/null || fail "install, umask $u"
    closed=$(find "$T/$u" -type d ! -perm -005; find "$T/$u" -type f ! -perm -004)
    [ -z "$closed" ] || fail "umask $u, unreadable: $closed"
    [ -x "$T/$u/usr/local/bin/calc32" ] || fail "program missing"
    S=$T/$u/usr/local/share
    grep -qx "Exec=calc32" "$S/applications/calc32.desktop" && grep -qx "Icon=calc32" "$S/applications/calc32.desktop" || fail "menu entry"
    for n in 16 22 24 32 48 64 128 256; do                          # width and height are the bytes 16 to 23 of a PNG file
        size=$(od -An -j16 -N8 -tu4 --endian=big "$S/icons/hicolor/${n}x$n/apps/calc32.png" | xargs)
        [ "$size" = "$n $n" ] || fail "the icon of $n pixels has $size"
    done
    [ -s "$S/man/man1/calc32.1" ] || fail "no manual page"
    [ -s "$S/icons/hicolor/scalable/apps/calc32.svg" ] || fail "no icon for other sizes"
    touch "$T/$u/usr/local/share/applications/other.desktop"        # not our file
    drop $u >/dev/null || fail "uninstall, umask $u"
    [ -f "$T/$u/usr/local/share/applications/other.desktop" ] || fail "removed a file that is not ours"
    [ ! -e "$T/$u/usr/local/share/icons" ] && [ ! -e "$T/$u/usr/local/share/man" ] || fail "empty directories left"
    [ "$(find "$T/$u" -type f | wc -l)" = 1 ] || fail "files left"
done

# permissions of existing directories stay as they are; root is refused before copying
A=$T/022/usr/local/share/applications
chmod 750 "$A"
if [ "$(id -u)" = 0 ]; then
    put 022 >/dev/null 2>&1 && fail "unreadable directory not noticed"
    [ ! -e "$T/022/usr/local/bin/calc32" ] || fail "something was copied in spite of the refusal"
fi
[ "$(stat -c %a "$A")" = 750 ] || fail "changed permissions of a directory that is not ours"
rm -f "$M"
echo "install and uninstall are fine"
