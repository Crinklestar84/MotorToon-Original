#!/bin/sh
# Puts the game into the menu of programs, from the folder it is in now.  add-to-menu.sh remove  takes it out again.
HERE=$(dirname "$(readlink -f "$0")"); D=${XDG_DATA_HOME:-$HOME/.local/share}/applications; F=$D/motortoon.desktop
if [ "$1" = remove ]; then rm -f "$F"; echo "Removed from the menu."; exit; fi
mkdir -p "$D" && cat > "$F" <<X
[Desktop Entry]
Type=Application
Name=Motor Toon Grand Prix
Exec="$HERE/MotorToon"
Path=$HERE
Icon=$HERE/motortoon.png
Categories=Game;
X
echo "Motor Toon Grand Prix is in the menu now, under Games. If you move the folder, run this again."
