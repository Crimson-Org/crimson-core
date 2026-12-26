#!/bin/sh
# Install the Arch Linux packages that an application's AppImage is built from, in a fresh container
#
# Packages built to be small take the place of the large ones where the application loses nothing

set -eu
pacman -S --needed --noconfirm "$@"

small="icu-mini libxml2-mini"
# The small GTK plays no video or sound, so an application that brings media plugins keeps the whole one
case " $* " in
*" gst-plugins-"*) small="$small ffmpeg-mini opus-mini" ;;
*) small="$small gtk4-mini" ;;
esac
get-debloated-pkgs --add-mesa --prefer-nano $small
