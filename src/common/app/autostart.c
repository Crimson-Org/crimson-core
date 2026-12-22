#include <gio/gio.h>
#include <glib/gstdio.h>
#include <string.h>

#include "common/app/autostart.h"
#include "common/app/identity.h"
#include "common/storage/key-store.h"

#define ENTRY_GROUP "Desktop Entry"
#define SELF_PATH "/proc/self/exe"


static char *get_entry_path(void) {
	g_autofree char *name = g_strconcat(get_application_identity()->id, ".desktop", NULL);
	return g_build_filename(g_get_user_config_dir(), "autostart", name, NULL);
}


/* An AppImage runs from a mounted copy that is gone after it quits, so the AppImage file itself is started. An update
 * moves the running program aside, so the path is the one from before any update */
static const char *find_program_path(void) {
	static char *path;
	const char *appimage = g_getenv("APPIMAGE");
	if (appimage && *appimage)
		return appimage;
	if (!path)
		path = g_file_read_link(SELF_PATH, NULL);
	return path;
}


/* Desktop entries take a path in double quotes, with a backslash before the characters they reserve */
static char *quote_for_entry(const char *path) {
	GString *quoted = g_string_new("\"");
	for (const char *step = path; *step; step++) {
		if (strchr("\"`$\\", *step))
			g_string_append_c(quoted, '\\');
		g_string_append_c(quoted, *step);
	}
	g_string_append_c(quoted, '"');
	return g_string_free(quoted, FALSE);
}


void apply_autostart(gboolean starts_at_login) {
	g_autofree char *path = get_entry_path();
	const char *program = find_program_path();
	if (!starts_at_login) {
		g_unlink(path);
		return;
	}
	if (!program)
		return;
	const ApplicationIdentity *identity = get_application_identity();
	g_autofree char *quoted = quote_for_entry(program);
	g_autofree char *command = g_strdup_printf("%s --%s", quoted, HIDDEN_FLAG);
	g_autoptr(GKeyFile) entry = g_key_file_new();
	g_key_file_set_string(entry, ENTRY_GROUP, "Type", "Application");
	g_key_file_set_string(entry, ENTRY_GROUP, "Name", identity->name);
	g_key_file_set_string(entry, ENTRY_GROUP, "Exec", command);
	g_key_file_set_string(entry, ENTRY_GROUP, "Icon", identity->id);
	g_key_file_set_boolean(entry, ENTRY_GROUP, "Terminal", FALSE);
	g_key_file_set_boolean(entry, ENTRY_GROUP, "X-GNOME-Autostart-enabled", TRUE);
	g_autofree char *folder = g_path_get_dirname(path);
	g_mkdir_with_parents(folder, 0700);
	save_key_file(entry, path);
}
