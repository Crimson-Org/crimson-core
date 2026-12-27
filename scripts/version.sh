#!/bin/sh
# Write the application's version to build/version.c, run from the project folder by its build task
#
# APPLICATION_VERSION names the release, and any other build is named after its day

set -eu
file=build/version.c
code="const char APPLICATION_VERSION[] = \"${APPLICATION_VERSION:-$(date +%Y.%m.%d)}\";"
mkdir -p build
# A file that stays the same is not compiled again
if [ ! -f "$file" ] || [ "$(cat "$file")" != "$code" ]; then
	printf '%s\n' "$code" > "$file"
fi
