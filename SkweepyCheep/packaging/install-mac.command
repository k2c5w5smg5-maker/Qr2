#!/bin/bash
# Installs the Skweepy Cheep VST3 for Ableton Live (and any other VST3 host) and the standalone app.
#   VST3 -> /Library/Audio/Plug-Ins/VST3       (the folder Live scans for VST3s; needs your Mac password)
#   app  -> /Applications
# It also clears macOS's "downloaded from the internet" flag, without which Live silently skips
# a plug-in that is not notarised by Apple.
set -e
cd "$(dirname "$0")"

PLUGIN="Skweepy Cheep.vst3"
APP="Skweepy Cheep.app"
VST3_DIR="/Library/Audio/Plug-Ins/VST3"

if [ ! -d "$PLUGIN" ]; then
  echo "Can't find \"$PLUGIN\" next to this installer. Unzip the whole download and run it from there."
  read -n 1 -s -r -p "Press any key to close."
  exit 1
fi

echo "Installing Skweepy Cheep."
echo "macOS will ask for your Mac login password (nothing is shown while you type)."
echo

if sudo mkdir -p "$VST3_DIR" && sudo rm -rf "$VST3_DIR/$PLUGIN" && sudo cp -R "$PLUGIN" "$VST3_DIR/"; then
  sudo xattr -dr com.apple.quarantine "$VST3_DIR/$PLUGIN" 2>/dev/null || true
  echo "Installed  $VST3_DIR/$PLUGIN"
else
  # no admin rights: fall back to the per-user folder
  VST3_DIR="$HOME/Library/Audio/Plug-Ins/VST3"
  mkdir -p "$VST3_DIR"
  rm -rf "$VST3_DIR/$PLUGIN"
  cp -R "$PLUGIN" "$VST3_DIR/"
  xattr -dr com.apple.quarantine "$VST3_DIR/$PLUGIN" 2>/dev/null || true
  echo "Installed  $VST3_DIR/$PLUGIN  (your user folder)"
fi

if [ -d "$APP" ]; then
  if sudo rm -rf "/Applications/$APP" && sudo cp -R "$APP" /Applications/; then
    sudo xattr -dr com.apple.quarantine "/Applications/$APP" 2>/dev/null || true
    echo "Installed  /Applications/$APP"
  fi
fi

echo
echo "Done. Now (re)start Ableton Live, open Settings > Plug-Ins, make sure"
echo "\"Use VST3 Plug-In System Folders\" is on, and hold Option while clicking Rescan."
echo
read -n 1 -s -r -p "Press any key to close this window."
