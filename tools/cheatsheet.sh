#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# The cheat sheet (tools/make_cheatsheet.py) as two PDFs, A4 front and back: white to print, black for a screen. Needs
# Google Chrome (CHROME: its program, if it is not where macOS has it). The page itself: build/drumtonic-cheatsheet.html
#   tools/cheatsheet.sh 0.1        -> docs/cheatsheet/drumtonic-cheatsheet-{light,dark}.pdf
set -e
cd "$(dirname "$0")/.."
CHROME="${CHROME:-/Applications/Google Chrome.app/Contents/MacOS/Google Chrome}"
mkdir -p build docs/cheatsheet
python3 tools/make_cheatsheet.py "${1:?version}" -o build/drumtonic-cheatsheet.html
T=$(mktemp -d)
for v in light dark; do
    sed "s/<html lang=\"en\">/<html lang=\"en\" data-theme=\"$v\">/" build/drumtonic-cheatsheet.html > "$T/$v.html"
    "$CHROME" --headless=new --disable-gpu --user-data-dir="$T/p" --no-pdf-header-footer \
        --print-to-pdf="$PWD/docs/cheatsheet/drumtonic-cheatsheet-$v.pdf" "file://$T/$v.html" 2>/dev/null
    echo "docs/cheatsheet/drumtonic-cheatsheet-$v.pdf"
done
rm -rf "$T"
