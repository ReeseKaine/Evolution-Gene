#!/bin/bash
# package_release.sh -- build both versions and pack the release in
# G:\GAMERELEASES\SPACE-INVADERS-IG\EVOLUTION-GENE\releases:
#     Evolution-Gene-v<version>-Windows.zip    Evolution-Gene-v<version>-Linux.tar.gz
# The version is in port/VERSION (also the exe's Properties -> Details). The READMEs' masters are
# port/windows/README.txt and port/linux/README.txt (first line: the version). No game files go in.
set -e
cd "$(dirname "$0")/.."
VERSION=$(cat port/VERSION)
for r in port/windows/README.txt port/linux/README.txt; do
    head -1 "$r" | grep -q "version $VERSION\$" || { echo "$r: first line does not say version $VERSION"; exit 1; }
done
REL=/mnt/g/GAMERELEASES/SPACE-INVADERS-IG/EVOLUTION-GENE/releases
mkdir -p "$REL"
rm -f "$REL/Evolution-Gene-Windows.zip" "$REL/Evolution-Gene-Linux.tar.gz"   # (the old names, without a version)

# ---- Windows ----
make -C port -f Makefile.win -j8
W=build/win/Evolution-Gene
sed 's/$/\r/' port/windows/README.txt > "$W/README.txt"   # (Windows line ends)
python3 - "$REL/Evolution-Gene-v$VERSION-Windows.zip" <<'PY'
import os, sys, zipfile
os.chdir('build/win')
with zipfile.ZipFile(sys.argv[1], 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as z:
    for root, dirs, files in os.walk('Evolution-Gene'):
        dirs.sort()
        for f in sorted(files):
            p = os.path.join(root, f)
            # nothing of the game's may slip in
            if f.lower().endswith(('.bin', '.gz', '.xex', '.wma', '.sdat', '.zip')) or 'Media' in p or '_tables' in f:
                sys.exit('unexpected file: ' + p)
            z.write(p, p)
PY

# ---- Linux ----
bash tools/package_linux.sh
