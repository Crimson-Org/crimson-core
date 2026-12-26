#!/bin/sh
# Make the program's texts in each language of po/, run from the project folder by its build task
#
# PROGRAM names the texts, which the program finds in share/locale beside itself. A folder in po/ holds more of them, such
# as the names of emoji that a standard has in every language

set -eu
fresh=build/locale
rm -rf -- "$fresh"
for texts in po/*.po; do
	language=$(basename "$texts" .po)
	folder=$fresh/$language/LC_MESSAGES
	set -- "$texts"
	for more in po/*/"$language.po"; do
		[ -f "$more" ] && set -- "$@" "$more"
	done
	mkdir -p "$folder"
	# Only the first file has a header that counts
	msgcat --use-first --output-file=build/texts.po "$@"
	msgfmt --check --output-file="$folder/$PROGRAM.mo" build/texts.po
done
# A running program goes on reading the old files, so new ones take their place
mkdir -p share
rm -rf -- share/locale
mv "$fresh" share/locale
