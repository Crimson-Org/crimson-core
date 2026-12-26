#include <gtk/gtk.h>

#include "common/app/browser.h"
#include "common/app/language.h"

typedef struct {
	void (*failed)(gpointer data);
	gpointer data;
} Opening;


static void finish_opening(GObject *source, GAsyncResult *result, gpointer data) {
	g_autofree Opening *opening = data;
	g_autoptr(GError) error = NULL;

	if (g_app_info_launch_default_for_uri_finish(result, &error)
		|| g_error_matches(error, G_IO_ERROR, G_IO_ERROR_CANCELLED))
		return;
	g_warning("the browser did not open: %s", error->message);
	opening->failed(opening->data);
}


void open_in_browser(const char *address, void (*failed)(gpointer data), gpointer data) {
	/* GtkUriLauncher gives the browser the language of this program */
	g_autoptr(GdkAppLaunchContext) context = gdk_display_get_app_launch_context(gdk_display_get_default());
	g_auto(GStrv) variables = list_computer_variables();
	const char *language = g_environ_getenv(variables, LANGUAGE_VARIABLE);
	Opening *opening = g_new(Opening, 1);

	*opening = (Opening){failed, data};
	if (language)
		g_app_launch_context_setenv(G_APP_LAUNCH_CONTEXT(context), LANGUAGE_VARIABLE, language);
	else
		g_app_launch_context_unsetenv(G_APP_LAUNCH_CONTEXT(context), LANGUAGE_VARIABLE);
	g_app_info_launch_default_for_uri_async(address, G_APP_LAUNCH_CONTEXT(context), NULL, finish_opening, opening);
}
