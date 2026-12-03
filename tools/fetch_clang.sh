#!/usr/bin/env bash
# Fetch the pinned C166 clang (https://github.com/Dante383/openc166-llvm, with
# openc166's C runtime) into build/tools/c166-clang/, where tools/cc.py finds it.
# The download is verified against a SHA-256 pinned here; bump both together.
set -euo pipefail

VERSION=0.2.29
SHA256=1c29599669508e821090fe571c7424f2cf397f963bd2f1782752cbf61eec6aa0  # openc166-llvm-$VERSION-linux-x86_64.tar.xz
NAME="openc166-llvm-$VERSION-linux-x86_64"
URL="https://github.com/Dante383/openc166-llvm/releases/download/v$VERSION/$NAME.tar.xz"

tools="$(cd "$(dirname "$0")/.." && pwd)/build/tools"
dest="$tools/c166-clang"
stamp="$dest/VERSION"
if [ -x "$dest/bin/clang" ] && [ "$(cat "$stamp" 2>/dev/null)" = "$VERSION" ]; then
    echo "C166 clang $VERSION already in $dest"
    exit 0
fi
mkdir -p "$tools"
tar="$tools/$NAME.tar.xz"
curl -fsSL -o "$tar" "$URL"
echo "$SHA256  $tar" | sha256sum -c --quiet -
rm -rf "$dest" "$tools/$NAME"
tar -xJf "$tar" -C "$tools"
mv "$tools/$NAME" "$dest"
echo "$VERSION" > "$stamp"
rm -f "$tar"
"$dest/bin/clang" --version | head -1
