# Shared by the install, uninstall, archive and AppImage scripts, which source it from the project folder
#
# APPLICATION_ID names the application, whose desktop files, icons, metainfo, file types and service menu live in
# assets/, PROGRAM names its texts in share/locale, whose languages come from po/, data/ holds the files that it loads
# while it runs, and EXTRA_LICENSES lists name=path pairs for what it bundles

# Prints the version that the build wrote into the program
read_version() {
	sed 's/.*"\(.*\)".*/\1/' build/version.c
}

# Prints the file $2 with its texts in every language, where $1 is --desktop or --xml
translate() {
	if [ ! -d po ]; then
		cat "$2"
		return
	fi
	# msgfmt takes the languages of a folder from the list in it
	languages=build/languages
	rm -rf -- "$languages"
	mkdir -p "$languages"
	cp po/*.po "$languages/"
	(cd po && ls -- *.po) | sed 's/\.po$//' > "$languages/LINGUAS"
	msgfmt "$1" --template="$2" -d "$languages" -o -
}

# Writes the desktop file $1, which starts $2, to $3. A pipe would hide that the languages failed
write_desktop_file() {
	translated=$(translate --desktop "$1")
	printf '%s\n' "$translated" | sed "s|@EXEC@|$2|" > "$3"
}

# Writes the metainfo file $1, which app stores read, to $2 with the release that this build is
write_metainfo() {
	translated=$(translate --xml "$1")
	version=$(read_version)
	date=$(printf '%s' "$version" | cut -d . -f 1-3 | tr . -)
	printf '%s\t<releases>\n\t\t<release version="%s" date="%s"/>\n\t</releases>\n</component>\n' \
		"${translated%</component>*}" "$version" "$date" > "$2"
}

# Puts the program's texts in every language under $1/share
install_texts() {
	for texts in share/locale/*/LC_MESSAGES/"$PROGRAM.mo"; do
		if [ -f "$texts" ]; then
			install -Dm644 "$texts" "$1/$texts"
		fi
	done
}

# Puts the files that the program loads under $1/share. The folder has the name of the application, since the one named
# after the program holds the user's own files in ~/.local
install_data() {
	if [ -d data ]; then
		# A running program goes on reading the old files, so new ones take their place
		rm -rf -- "${1:?}/share/${APPLICATION_ID:?}"
		mkdir -p "$1/share/$APPLICATION_ID"
		cp -R data/. "$1/share/$APPLICATION_ID"
	fi
}

# Puts the desktop files, icons, metainfo, file types, texts and data under $1/share, with each desktop file starting $2
install_desktop_files() {
	share=$1/share
	mkdir -p "$share/applications"
	for desktop in assets/"$APPLICATION_ID"*.desktop.in; do
		write_desktop_file "$desktop" "$2" "$share/applications/$(basename "$desktop" .in)"
	done
	install -Dm644 "assets/icons/scalable/apps/$APPLICATION_ID.svg" "$share/icons/hicolor/scalable/apps/$APPLICATION_ID.svg"
	# Panels find a tray icon's symbolic form only in an installed icon theme, so an application that has one ships it
	symbolic=assets/icons/symbolic/apps/$APPLICATION_ID-symbolic.svg
	if [ -f "$symbolic" ]; then
		install -Dm644 "$symbolic" "$share/icons/hicolor/symbolic/apps/$APPLICATION_ID-symbolic.svg"
	fi
	mkdir -p "$share/metainfo"
	write_metainfo "assets/$APPLICATION_ID.metainfo.xml" "$share/metainfo/$APPLICATION_ID.metainfo.xml"
	install_texts "$1"
	install_data "$1"
	# An application that opens formats the desktop has no file type for ships those types itself
	types=assets/$APPLICATION_ID.mime.xml
	if [ -f "$types" ]; then
		install -Dm644 "$types" "$share/mime/packages/$APPLICATION_ID.xml"
	fi
	# An application that acts on folders or files from the file manager ships a KDE service menu, which KDE only
	# reads from a user folder when the file is executable
	menu=assets/$APPLICATION_ID.servicemenu.in
	if [ -f "$menu" ]; then
		mkdir -p "$share/kio/servicemenus"
		sed "s|@EXEC@|$2|" "$menu" > "$share/kio/servicemenus/$APPLICATION_ID.desktop"
		chmod 755 "$share/kio/servicemenus/$APPLICATION_ID.desktop"
	fi
}

remove_desktop_files() {
	share=$1/share
	for desktop in assets/"$APPLICATION_ID"*.desktop.in; do
		rm -f "$share/applications/$(basename "$desktop" .in)"
	done
	rm -f "$share/icons/hicolor/scalable/apps/$APPLICATION_ID.svg" \
		"$share/icons/hicolor/symbolic/apps/$APPLICATION_ID-symbolic.svg" "$share/metainfo/$APPLICATION_ID.metainfo.xml" \
		"$share/mime/packages/$APPLICATION_ID.xml" "$share/kio/servicemenus/$APPLICATION_ID.desktop" \
		"$share"/locale/*/LC_MESSAGES/"$PROGRAM.mo"
	rm -rf -- "${share:?}/${APPLICATION_ID:?}"
}

# Menus, icon themes and file types read these caches, and systems without the tools have no caches to refresh
refresh_desktop_caches() {
	if command -v update-desktop-database >/dev/null 2>&1; then
		update-desktop-database "$1/share/applications"
	fi
	if command -v gtk-update-icon-cache >/dev/null 2>&1; then
		gtk-update-icon-cache --quiet --ignore-theme-index "$1/share/icons/hicolor"
	fi
	if command -v update-mime-database >/dev/null 2>&1 && [ -d "$1/share/mime/packages" ]; then
		update-mime-database "$1/share/mime"
	fi
}

# The application's licence, and the notices of code it bundles under licenses/
install_licenses() {
	install -m 644 LICENSE "$1/"
	for pair in ${EXTRA_LICENSES:-}; do
		mkdir -p "$1/licenses/${pair%%=*}"
		install -m 644 "${pair#*=}" "$1/licenses/${pair%%=*}/"
	done
}
