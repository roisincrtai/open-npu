#!/bin/sh
set -eu
git config -f .gitmodules --get-regexp '^submodule\..*\.path$' |
while read -r key path; do
    test "$(dirname "$path")" = submodules && test ! -L "$path" || exit 1
    if test "$#" -gt 0 && test "$1" = --setup; then
        git submodule update --init -- "$path"
        git -C "$path" remote set-url --push origin disabled://read-only
    fi
    test "$(git -C "$path" remote)" = origin
    test "$(git -C "$path" remote get-url origin)" = "$(git config -f .gitmodules "$(echo "$key" | sed 's/\.path$/.url/')")"
    test "$(git -C "$path" remote get-url --push --all origin)" = disabled://read-only
    test "$(git -C "$path" rev-parse HEAD)" = "$(git rev-parse ":$path")"
    test -z "$(git -C "$path" status --porcelain)"
    echo "PASS $path pinned with origin push disabled"
done
