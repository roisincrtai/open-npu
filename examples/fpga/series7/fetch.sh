#!/bin/sh
# Fetch only the part, package, connectivity and configuration data.
set -eu
dest=$1 die=$2 part=$3 manifest=$4
base=https://raw.githubusercontent.com/f4pga/prjxray-db/0a0addedd73e7e4139d52a6d8db4258763e0f1f3/artix7
common=$(dirname "$0")/artix7.sha256
test -s "$manifest" && test -s "$common" || exit 1
mkdir -p "$dest"
digest() {
    if command -v sha256sum >/dev/null; then sha256sum "$1"
    else shasum -a 256 "$1"
    fi | cut -d' ' -f1
}
cat "$common" "$manifest" | while read -r expected file; do
    case "$file" in
        tilegrid.json|tileconn.json) path=$die/$file ;;
        part.json|package_pins.csv) path=$part/$file ;;
        *.db) path=$file ;;
        *) echo "Unexpected device file $file" >&2; exit 1 ;;
    esac
    target=$dest/$file
    if test -f "$target"; then
        test "$(digest "$target")" = "$expected" || { echo "Checksum mismatch for $target" >&2; exit 1; }
    else
        curl --fail --silent --show-error --location --retry 3 "$base/$path" -o "$target.tmp"
        test "$(digest "$target.tmp")" = "$expected" || { echo "Checksum mismatch for $path" >&2; exit 1; }
        mv "$target.tmp" "$target"
    fi
done
echo "Verified device data in $dest"
