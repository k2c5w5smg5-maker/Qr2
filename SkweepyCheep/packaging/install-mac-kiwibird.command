#!/bin/bash
# Installs the Kiwibird VST3 for Ableton Live (and any other VST3 host) and the standalone app.
#   VST3 -> /Library/Audio/Plug-Ins/VST3       (the folder Live scans for VST3s; needs your Mac password)
#   app  -> /Applications
# It also clears macOS's "downloaded from the internet" flag, without which Live silently skips
# a plug-in that is not notarised by Apple.
cd "$(dirname "$0")" || exit 1

PLUGIN="Kiwibird.vst3"
APP="Kiwibird.app"
SYSTEM_VST3="/Library/Audio/Plug-Ins/VST3"
USER_VST3="$HOME/Library/Audio/Plug-Ins/VST3"
# this synth used to be called "Skweepy Wavetable": that copy is removed, or Live would list the same plug-in twice
OLD_PLUGIN="Skweepy Wavetable.vst3"
OLD_APP="Skweepy Wavetable.app"

finish () {
  echo
  read -n 1 -s -r -p "Press any key to close this window."
  echo
  exit "$1"
}

if [ ! -d "$PLUGIN" ]; then
  echo "Can't find \"$PLUGIN\" next to this installer. Unzip the whole download and run it from there."
  finish 1
fi

echo "Installing Kiwibird."
echo "macOS will ask for your Mac login password (nothing is shown while you type)."
echo

# copy to a temporary name first, so a failed copy never leaves you without the old version
if sudo mkdir -p "$SYSTEM_VST3" \
   && sudo rm -rf "$SYSTEM_VST3/$PLUGIN.new" \
   && sudo cp -R "$PLUGIN" "$SYSTEM_VST3/$PLUGIN.new" \
   && sudo rm -rf "$SYSTEM_VST3/$PLUGIN" \
   && sudo mv "$SYSTEM_VST3/$PLUGIN.new" "$SYSTEM_VST3/$PLUGIN"; then
  sudo xattr -dr com.apple.quarantine "$SYSTEM_VST3/$PLUGIN" 2>/dev/null
  echo "Installed  $SYSTEM_VST3/$PLUGIN"
  # an older copy in your user folder would show up in Live as a second Kiwibird
  rm -rf "$USER_VST3/$PLUGIN" 2>/dev/null
  sudo rm -rf "$SYSTEM_VST3/$OLD_PLUGIN" 2>/dev/null
  rm -rf "$USER_VST3/$OLD_PLUGIN" 2>/dev/null
else
  echo "Could not install for all users (no administrator rights?). Installing for you only instead."
  mkdir -p "$USER_VST3" \
    && rm -rf "$USER_VST3/$PLUGIN" \
    && cp -R "$PLUGIN" "$USER_VST3/" \
    && xattr -dr com.apple.quarantine "$USER_VST3/$PLUGIN" 2>/dev/null
  rm -rf "$USER_VST3/$OLD_PLUGIN" 2>/dev/null
  if [ -d "$USER_VST3/$PLUGIN" ]; then
    echo "Installed  $USER_VST3/$PLUGIN"
    if [ -d "$SYSTEM_VST3/$PLUGIN" ]; then
      echo "Note: an older copy is still in $SYSTEM_VST3. Remove it so Live doesn't show two."
    fi
  else
    echo "Installing the plug-in failed. See docs/ABLETON.md for installing it by hand."
    finish 1
  fi
fi

if [ -d "$APP" ]; then
  if sudo rm -rf "/Applications/$APP.new" && sudo cp -R "$APP" "/Applications/$APP.new" \
     && sudo rm -rf "/Applications/$APP" && sudo mv "/Applications/$APP.new" "/Applications/$APP"; then
    sudo xattr -dr com.apple.quarantine "/Applications/$APP" 2>/dev/null
    echo "Installed  /Applications/$APP"
    sudo rm -rf "/Applications/$OLD_APP" 2>/dev/null
  else
    echo "Could not install the standalone app (the plug-in is installed)."
  fi
fi

echo
echo "Done. Now (re)start Ableton Live, open Settings > Plug-Ins, make sure"
echo "\"Use VST3 Plug-In System Folders\" is on, and hold Option while clicking Rescan."
finish 0
