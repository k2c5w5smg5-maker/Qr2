#!/bin/bash
# Installs Skweepy Cheep for the current user (no admin password needed) and clears the
# "downloaded from the internet" flag so Ableton Live and other hosts will load it.
set -e
cd "$(dirname "$0")"

VST3="$HOME/Library/Audio/Plug-Ins/VST3"
AU="$HOME/Library/Audio/Plug-Ins/Components"
APPS="$HOME/Applications"
mkdir -p "$VST3" "$AU" "$APPS"

install_bundle () {   # install_bundle <bundle> <destination folder>
  if [ -e "$1" ]; then
    rm -rf "$2/$1"
    cp -R "$1" "$2/"
    xattr -dr com.apple.quarantine "$2/$1" 2>/dev/null || true
    echo "Installed  $2/$1"
  else
    echo "Not found: $1 (skipped)"
  fi
}

install_bundle "Skweepy Cheep.vst3" "$VST3"
install_bundle "Skweepy Cheep.component" "$AU"
install_bundle "Skweepy Cheep.app" "$APPS"

# make macOS notice the new Audio Unit without a restart
killall -9 AudioComponentRegistrar 2>/dev/null || true

echo
echo "Done. Start (or restart) Ableton Live and rescan plug-ins."
