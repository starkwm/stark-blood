#!/bin/sh
# Builds the example in a new project that uses the last commit of `macos` as an external package.
# Some compiler rules only apply across that boundary.
set -eu

blood=${BLOOD:-blood}
root=$(cd "$(dirname "$0")/.." && pwd)
rev=$(git -C "$root" rev-parse HEAD)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

cd "$work"
"$blood" new listen
cd listen
cp "$root/examples/listen/src/main.blood" main.blood
"$blood" pkg add "file://$root" --name=macos --path=pkg/macos --rev="$rev" \
  --allow-ffi --allow-callback stark_macos_app_changed --allow-callback stark_macos_layout_changed --allow-callback stark_macos_ready --allow-callback stark_macos_tap
"$blood" pkg lock
"$blood" build listen.main -o listen
