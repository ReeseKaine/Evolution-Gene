#!/bin/bash
# package_linux.sh -- build the Linux version and pack
# G:\GAMERELEASES\SPACE-INVADERS-IG\EVOLUTION-GENE\releases\Evolution-Gene-v<version>-Linux.tar.gz (port/VERSION)
# (evolution-gene + SDL3/FFmpeg libraries + README.txt + licenses/). No game files.
set -e
cd "$(dirname "$0")/.."
VERSION=$(cat port/VERSION)
make -C port -j8
REL=/mnt/g/GAMERELEASES/SPACE-INVADERS-IG/EVOLUTION-GENE/releases
STAGE=$HOME/si-release-stage   # a Linux folder: G: ignores file permissions
rm -rf "${STAGE:?}"
D=$STAGE/Evolution-Gene
mkdir -p "$D/licenses" "$REL"
cp build/linux/evolution-gene "$D/"
strip "$D/evolution-gene"
for l in libSDL3.so.0 libavformat.so.61 libavcodec.so.61 libswresample.so.5 libavutil.so.59; do
    cp -L "build/linux/$l" "$D/"   # the file, under the name the program asks for
done
cp port/linux/README.txt "$D/README.txt"
cp build/linux/licenses/* "$D/licenses/"
find "$D" -type d -exec chmod 755 {} +
find "$D" -type f -exec chmod 644 {} +
chmod 755 "$D/evolution-gene"
# nothing of the game's may slip in
if find "$D" \( -iname "Media" -o -name "*.bin" -o -name "*.xex" -o -name "*_tables.h" -o -name "*.zip" \) | grep -q .; then
    echo "unexpected files in $D"; exit 1
fi
tar -C "$STAGE" --owner=0 --group=0 -czf "$REL/Evolution-Gene-v$VERSION-Linux.tar.gz" Evolution-Gene
rm -rf "${STAGE:?}"
ls -l "$REL"
