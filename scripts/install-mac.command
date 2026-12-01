#!/bin/bash
# Installs SoundMatch Synth (AU + VST3) for the current user and removes the
# download quarantine flag so Logic Pro can load it.
set -e
cd "$(dirname "$0")"

AU_DIR="$HOME/Library/Audio/Plug-Ins/Components"
VST3_DIR="$HOME/Library/Audio/Plug-Ins/VST3"
mkdir -p "$AU_DIR" "$VST3_DIR"

rm -rf "$AU_DIR/SoundMatch Synth.component" "$VST3_DIR/SoundMatch Synth.vst3"
cp -R "SoundMatch Synth.component" "$AU_DIR/"
cp -R "SoundMatch Synth.vst3" "$VST3_DIR/"

xattr -dr com.apple.quarantine "$AU_DIR/SoundMatch Synth.component" 2>/dev/null || true
xattr -dr com.apple.quarantine "$VST3_DIR/SoundMatch Synth.vst3" 2>/dev/null || true
xattr -dr com.apple.quarantine "SoundMatch Synth.app" 2>/dev/null || true

# Make macOS rescan Audio Units
killall -9 AudioComponentRegistrar 2>/dev/null || true

echo ""
echo "SoundMatch Synth installed:"
echo "  AU:   $AU_DIR/SoundMatch Synth.component"
echo "  VST3: $VST3_DIR/SoundMatch Synth.vst3"
echo ""
echo "Restart Logic Pro. You find it under: Instrument slot > AU Instruments > SoundMatch Audio > SoundMatch Synth"
