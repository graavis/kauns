#!/bin/sh
# SPDX-FileCopyrightText: 2026 Dāvis (graavis)
# SPDX-License-Identifier: AGPL-3.0-only
# Makes dist/Kauns-<version>-Linux.tar.gz from the built plugin.
set -eu
cd "$(dirname "$0")/../.."
V="$(sed -n 's/^project(Kauns VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt)"; N="Kauns-$V-Linux"; D="build/package/$N"
rm -rf build/package; mkdir -p "$D" dist; cp -R "build/Kauns_artefacts/Release/VST3/Kauns.vst3" "$D/"
mkdir -p "$D/Kauns.vst3/Contents/Resources"; cat LICENSE THIRD-PARTY-LICENSES.txt > "$D/Kauns.vst3/Contents/Resources/Licenses.txt"
strip --strip-unneeded "$D/Kauns.vst3/Contents/x86_64-linux/Kauns.so"
sed "s/@VERSION@/$V/" packaging/linux/README.txt > "$D/README.txt"; cp packaging/linux/install.sh "$D/"; chmod +x "$D/install.sh"
tar --owner=0 --group=0 -C build/package -czf "dist/$N.tar.gz" "$N"
