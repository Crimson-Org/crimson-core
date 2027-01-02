#!/bin/sh
# Pack a built application into an AppImage in dist/, run from the project folder by its appimage task
#
# quick-sharun bundles every library down to the C library and the DwarFS runtime needs no FUSE,
# so the AppImage starts on any Linux system, and the build host should be Arch Linux
#
# PROGRAM and APPLICATION_ID name the application, EXTRA_PROGRAMS lists other built programs to pack with it, which
# start when their name is the first argument, EXTRA_LIBRARIES lists libraries of the build host that the application
# loads by itself, and EXTRA_LICENSES lists name=path pairs for bundled code

set -eu
architecture=$(uname -m)
repository=${GITHUB_REPOSITORY:-Crimson-Org/$PROGRAM}
staging=$(mktemp -d "${TMPDIR:-/tmp}/$PROGRAM-appimage.XXXXXX")
trap 'rm -rf -- "$staging"' EXIT

. "$(dirname "$0")/desktop-files.sh"
version=$(read_version)
write_desktop_file "assets/$APPLICATION_ID.desktop.in" "$PROGRAM" "$staging/$APPLICATION_ID.desktop"
# AppImages are named after the application as people read it, with _ for blanks
name=$(sed -n 's/^Name=//p' "$staging/$APPLICATION_ID.desktop" | head -n 1 | tr ' ' '_')
export APPDIR="$staging/AppDir"
export DESKTOP="$staging/$APPLICATION_ID.desktop"
export ICON="$PWD/assets/icons/scalable/apps/$APPLICATION_ID.svg"
export OUTPATH="$PWD/dist"
export OUTNAME="$name-$version-linux-$architecture.AppImage"
# Installers show this version, which the packer writes into the desktop file
export VERSION="$version"
export MAIN_BIN="$PROGRAM"
export STARTUPWMCLASS="$APPLICATION_ID"
export GTK_FIX_NONSENSE=1
export ADD_HOOKS="self-updater.hook"
# quick-sharun brings PipeWire's own plugins only for a program that links to it, and not for GStreamer's plugin that does
if [ -e /usr/lib/gstreamer-1.0/libgstpipewire.so ]; then
	export DEPLOY_PIPEWIRE=1
fi

# The updater reads this to fetch only the changed blocks of the newest release
export UPINFO="gh-releases-zsync|${repository%/*}|${repository#*/}|latest|$name-*-linux-$architecture.AppImage.zsync"

# quick-sharun patches /usr paths in binaries to /tmp names it picks at random for every build,
# so names taken from the application ID keep unchanged files identical and zsync downloads stay small
path_names=$(printf '%s' "$APPLICATION_ID" | sha256sum)
_tmp_bin=$(printf '%s' "$path_names" | cut -c 1-3)
_tmp_lib=$(printf '%s' "$path_names" | cut -c 4-6)
_tmp_share=$(printf '%s' "$path_names" | cut -c 7-11)
export _tmp_bin _tmp_lib _tmp_share

# The packer's own options plus one fixed file time, so builds of the same files match byte for byte
export DWARFS_COMP="zstd:level=22 -S26 -B2 --set-time=0"

strip "build/$PROGRAM" ${EXTRA_PROGRAMS:-}
quick-sharun "build/$PROGRAM" ${EXTRA_PROGRAMS:-} ${EXTRA_LIBRARIES:-}

# quick-sharun lists the library folders in a random order
sort -o "$APPDIR/lib/lib.path" "$APPDIR/lib/lib.path"

# An installer that manages the AppImage also updates it, so the bundled updater stays quiet there
self_updater="$APPDIR/bin/10-self-updater.hook"
if ! grep -q 'is_cmd --any am ' "$self_updater"; then
	printf '%s\n' "The updater hook in $self_updater changed, so it cannot be told about other installers" >&2
	exit 1
fi
sed -i 's/is_cmd --any am /is_cmd --any appimage-installer am /' "$self_updater"

cp "$(dirname "$0")/appimage-drawing.hook" "$APPDIR/bin/"

# A system without GNOME's symbols would show a broken picture for each one that the application uses
mkdir -p "$APPDIR/share/icons/Adwaita"
cp -R /usr/share/icons/Adwaita/index.theme /usr/share/icons/Adwaita/symbolic "$APPDIR/share/icons/Adwaita/"

install_desktop_files "$APPDIR" "$PROGRAM"
install_licenses "$APPDIR"
# AppImage tools look for the description under usr/
ln -s .. "$APPDIR/usr"
rm -f -- "$OUTPATH"/*.AppImage*
quick-sharun --make-appimage
