#include <string.h>

#include "common/app/desktop-quiet.h"

#define SHOWS_BANNERS "show-banners"

/* The desktop's notifications, whose Inhibited tells of Do Not Disturb, such as in KDE */
static GDBusProxy *service;
/* GNOME tells of it only in its settings */
static GSettings *gnome;


static void keep_service(GObject *object, GAsyncResult *result, gpointer data) {
	g_autoptr(GError) error = NULL;

	service = g_dbus_proxy_new_finish(result, &error);
	if (!service)
		g_message("the desktop did not say whether it is quiet: %s", error->message);
}


void watch_desktop_quiet(void) {
	const char *SCHEMA = "org.gnome.desktop.notifications";
	const char *SERVICE = "org.freedesktop.Notifications";
	const char *desktop = g_getenv("XDG_CURRENT_DESKTOP");
	GDBusConnection *bus = g_application_get_dbus_connection(g_application_get_default());
	GSettingsSchemaSource *schemas = g_settings_schema_source_get_default();
	g_autoptr(GSettingsSchema) schema = schemas ? g_settings_schema_source_lookup(schemas, SCHEMA, TRUE) : NULL;

	if (schema && g_settings_schema_has_key(schema, SHOWS_BANNERS) && desktop && strstr(desktop, "GNOME"))
		gnome = g_settings_new(SCHEMA);
	if (bus)
		g_dbus_proxy_new(bus, G_DBUS_PROXY_FLAGS_DO_NOT_CONNECT_SIGNALS | G_DBUS_PROXY_FLAGS_DO_NOT_AUTO_START, NULL,
			SERVICE, "/org/freedesktop/Notifications", SERVICE, NULL, keep_service, NULL);
}


gboolean is_desktop_quiet(void) {
	g_autoptr(GVariant) inhibited = service ? g_dbus_proxy_get_cached_property(service, "Inhibited") : NULL;

	if (inhibited && g_variant_is_of_type(inhibited, G_VARIANT_TYPE_BOOLEAN))
		return g_variant_get_boolean(inhibited);
	return gnome && !g_settings_get_boolean(gnome, SHOWS_BANNERS);
}
