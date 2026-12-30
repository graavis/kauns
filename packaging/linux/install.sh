#!/bin/sh
# SPDX-FileCopyrightText: 2026 Dāvis (graavis)
# SPDX-License-Identifier: AGPL-3.0-only
# Installs Kauns for you alone, in ~/.vst3, in place of any that is already there. No administrator rights needed.
#   ./install.sh            install or update
#   ./install.sh remove     remove
set -eu
N="Kauns.vst3"; from="$(cd "$(dirname "$0")" && pwd)/$N"; dir="${HOME:?}/.vst3"; to="$dir/$N"
if [ "${1:-}" = remove ]; then rm -rf "$to"; echo "Kauns is removed."; exit 0; fi
[ "$(uname -m)" = x86_64 ] || { echo "Kauns needs a 64-bit Intel or AMD computer; this one is $(uname -m)."; exit 1; }
[ -f "$from/Contents/x86_64-linux/Kauns.so" ] || { echo "$N should be next to this script. Unpack the whole download first."; exit 1; }
mkdir -p "$dir"; rm -rf "$to.new"; cp -R "$from" "$to.new"; rm -rf "$to"; mv "$to.new" "$to"
echo "Kauns is installed in $to"
for other in "/usr/lib/vst3/$N" "/usr/local/lib/vst3/$N"; do [ ! -e "$other" ] || echo "There is another one in $other. Remove that one, or your music app may open it instead."; done
echo "Restart your music app. If Kauns is missing there, rescan plug-ins."
