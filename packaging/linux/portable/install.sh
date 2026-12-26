#!/bin/sh
# Installs ProxyMaster for the current user, or somewhere else: ./install.sh [PREFIX]
set -eu
prefix=${1:-"$HOME/.local"}
cd "$(dirname "$0")"
mkdir -p "$prefix/bin" "$prefix/share"
# Remove the files of an older version first. Templates and settings are in ~/.proxymaster, and are kept.
rm -rf "$prefix/share/proxymaster"
cp -f bin/proxymaster "$prefix/bin/"
cp -R share/. "$prefix/share/"
# A desktop session doesn't always have ~/.local/bin in its PATH, so use the full path.
# Paths with characters that need escaping in a desktop file keep the plain command.
case $prefix in
  *[!A-Za-z0-9/._\ +@:,=\(\)-]*) echo "Add $prefix/bin to your PATH to use the application menu" ;;
  *) sed "s|^Exec=proxymaster|Exec=\"$prefix/bin/proxymaster\"|" share/applications/proxymaster.desktop \
       > "$prefix/share/applications/proxymaster.desktop" ;;
esac
if command -v update-mime-database >/dev/null; then update-mime-database "$prefix/share/mime" || true; fi
if command -v update-desktop-database >/dev/null; then update-desktop-database "$prefix/share/applications" || true; fi
if command -v gtk-update-icon-cache >/dev/null; then gtk-update-icon-cache -qtf "$prefix/share/icons/hicolor" || true; fi
echo "Installed. Start ProxyMaster from the application menu, or run $prefix/bin/proxymaster"
