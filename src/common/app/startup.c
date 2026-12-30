#include <errno.h>
#include <unistd.h>

#include <adwaita.h>
#include <glib/gi18n.h>

#include "common/app/autostart.h"
#include "common/app/startup.h"
#include "common/widgets/button-presses.h"
#include "common/app/frame-rate.h"
#include "common/app/language.h"
#include "common/app/log.h"
#include "common/storage/key-store.h"
#include "common/widgets/dialogs.h"
#include "common/widgets/spacing.h"
#include "common/window/lost-releases.h"

#define COMMON_STYLE "common.css"

static const ApplicationSetup *current_setup;
static gboolean is_restarting;


typedef struct {
	GSourceFunc function;
	gpointer data;
	GDestroyNotify destroy;
} FrameRequest;


static gboolean run_frame_request(GtkWidget *widget, GdkFrameClock *clock, gpointer data) {
	FrameRequest *request = data;
	request->function(request->data);
	return G_SOURCE_REMOVE;
}


/* Runs after the request ran, or when the widget went away before its frame */
static void free_frame_request(gpointer data) {
	FrameRequest *request = data;
	if (request->destroy)
		request->destroy(request->data);
	g_free(request);
}


void run_after_frame(GtkWidget *widget, GSourceFunc function, gpointer data, GDestroyNotify destroy) {
	FrameRequest *request = g_new0(FrameRequest, 1);
	*request = (FrameRequest){function, data, destroy};
	gtk_widget_add_tick_callback(widget, run_frame_request, request, free_frame_request);
}


static void add_style_resource(const char *path) {
	g_autoptr(GtkCssProvider) style = gtk_css_provider_new();
	gtk_css_provider_load_from_resource(style, path);
	gtk_style_context_add_provider_for_display(gdk_display_get_default(), GTK_STYLE_PROVIDER(style),
		GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
}


void load_style_resource(const char *name) {
	g_autofree char *path = get_resource_path(name);
	add_style_resource(path);
}


#define SPACING_VARIABLE(name, value) "--spacing-" name ": " G_STRINGIFY(value) "px;"

/* The spacing scale reaches the stylesheets as named values, such as var(--spacing-normal), so a gap in CSS and the
 * same gap in code always come from one number */
static const char SPACING_STYLE[] = ":root {"
	SPACING_VARIABLE("hairline", SPACING_HAIRLINE) SPACING_VARIABLE("fine", SPACING_FINE)
	SPACING_VARIABLE("tight", SPACING_TIGHT) SPACING_VARIABLE("small", SPACING_SMALL)
	SPACING_VARIABLE("snug", SPACING_SNUG) SPACING_VARIABLE("compact", SPACING_COMPACT)
	SPACING_VARIABLE("normal", SPACING_NORMAL) SPACING_VARIABLE("roomy", SPACING_ROOMY)
	SPACING_VARIABLE("wide", SPACING_WIDE) SPACING_VARIABLE("large", SPACING_LARGE)
	SPACING_VARIABLE("huge", SPACING_HUGE) "}";


static void load_core_style(void) {
	g_autoptr(GtkCssProvider) spacing = gtk_css_provider_new();
	gtk_css_provider_load_from_string(spacing, SPACING_STYLE);
	gtk_style_context_add_provider_for_display(gdk_display_get_default(), GTK_STYLE_PROVIDER(spacing),
		GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	add_style_resource(CORE_RESOURCES "/" COMMON_STYLE);
}


static GtkWidget *get_active_window(GApplication *application) {
	return GTK_WIDGET(gtk_application_get_active_window(GTK_APPLICATION(application)));
}


static void show_about(GSimpleAction *action, GVariant *parameter, gpointer application) {
	const ApplicationIdentity *identity = get_application_identity();
	g_autofree char *source_page = g_strconcat("https://github.com/Crimson-Org/", identity->slug, NULL);
	AdwDialog *dialog = adw_about_dialog_new();
	adw_about_dialog_set_application_name(ADW_ABOUT_DIALOG(dialog), identity->name);
	adw_about_dialog_set_application_icon(ADW_ABOUT_DIALOG(dialog), identity->id);
	adw_about_dialog_set_version(ADW_ABOUT_DIALOG(dialog), identity->version);
	adw_about_dialog_set_website(ADW_ABOUT_DIALOG(dialog), current_setup->website ? current_setup->website : source_page);
	if (current_setup->closes_dialogs_outside)
		close_on_outside_click(dialog);
	adw_dialog_present(dialog, get_active_window(application));
}


static void open_settings(GSimpleAction *action, GVariant *parameter, gpointer application) {
	GtkWidget *window = get_active_window(application);
	if (window)
		current_setup->show_settings(window);
}


static void close_program(GApplication *application) {
	if (current_setup->quit) {
		current_setup->quit(application);
		return;
	}
	/* Each window asks about its own unsaved work, and closing one takes it off the application's list, so the
	 * list is copied first */
	GList *windows = g_list_copy(gtk_application_get_windows(GTK_APPLICATION(application)));
	for (GList *item = windows; item; item = item->next)
		gtk_window_close(item->data);
	g_list_free(windows);
}


/* Also after a restart that a window kept from happening, such as one with unsaved work */
static void quit(GSimpleAction *action, GVariant *parameter, gpointer application) {
	is_restarting = FALSE;
	close_program(application);
}


static void add_shortcuts(GtkApplication *application, const Shortcut *shortcuts, guint count) {
	for (guint index = 0; index < count; index++)
		gtk_application_set_accels_for_action(application, shortcuts[index].action, shortcuts[index].keys);
}


/* Every program has About, Settings when it has any, and Quit, with the same keys unless it gives others */
static void add_shell_actions(GApplication *application) {
	static const GActionEntry ENTRIES[] = {
		{"about", show_about, NULL, NULL, NULL, {0}},
		{"quit", quit, NULL, NULL, NULL, {0}},
		{"settings", open_settings, NULL, NULL, NULL, {0}},
	};
	static const Shortcut SHORTCUTS[] = {
		{"app.quit", {"<Control>q", NULL}},
		{"app.settings", {"<Control>comma", NULL}},
	};
	guint count = current_setup->show_settings ? G_N_ELEMENTS(ENTRIES) : G_N_ELEMENTS(ENTRIES) - 1;
	g_action_map_add_action_entries(G_ACTION_MAP(application), ENTRIES, count, application);
	add_shortcuts(GTK_APPLICATION(application), SHORTCUTS, current_setup->show_settings ? G_N_ELEMENTS(SHORTCUTS)
		: G_N_ELEMENTS(SHORTCUTS) - 1);
	add_shortcuts(GTK_APPLICATION(application), current_setup->shortcuts, current_setup->shortcut_count);
}


/* GTK fits letters to the pixels as it draws them, but by default measures them as they were before, which cuts off the
 * tops of some, such as the ring of an å, at many sizes */
static void measure_letters_as_drawn(void) {
	g_object_set(gtk_settings_get_default(), "gtk-font-rendering", GTK_FONT_RENDERING_MANUAL, "gtk-hint-font-metrics", TRUE,
		NULL);
}


static void start_up(GApplication *application) {
	note_startup_moment("Toolkit opened");
	gtk_window_set_default_icon_name(current_setup->identity.id);
	measure_letters_as_drawn();
	/* AdwApplication loads the program's own style.css from its resources, so only the shared one is added here */
	load_core_style();
	/* AdwApplication finds the program's own icons in its resources, so only the shared ones are added here */
	gtk_icon_theme_add_resource_path(gtk_icon_theme_get_for_display(gdk_display_get_default()),
		CORE_RESOURCES "/icons");
	match_button_press_areas();
	let_go_of_lost_presses(GTK_APPLICATION(application));
	add_shell_actions(application);
	if (current_setup->start_up)
		current_setup->start_up(application);
	note_startup_moment("Toolkit started");
}


static int handle_local_options(GApplication *application, GVariantDict *options, gpointer data) {
	if (g_variant_dict_contains(options, "version")) {
		g_print("%s %s\n", current_setup->identity.name, current_setup->identity.version);
		return EXIT_SUCCESS;
	}
	if (current_setup->handle_options)
		return current_setup->handle_options(application, options);
	return -1;
}


/* The setup is made before the language is known, so its texts are only marked with N_ */
static void add_options(GApplication *application, const GOptionEntry *options) {
	for (; options->long_name; options++) {
		GOptionEntry entries[] = {*options, G_OPTION_ENTRY_NULL};
		entries[0].description = gettext(options->description);
		g_application_add_main_option_entries(application, entries);
	}
}


void restart_application(void) {
	is_restarting = TRUE;
	close_program(g_application_get_default());
}


/* The new program gets no arguments, since a link or a start in the tray is long done */
static void start_anew(void) {
	const char *program = find_program_path();
	char *arguments[] = {(char *)program, NULL};
	g_auto(GStrv) variables = list_computer_variables();

	if (!program || execve(program, arguments, variables))
		g_printerr("The program could not start again: %s\n", program ? g_strerror(errno) : "its path is unknown");
}


int run_application(const ApplicationSetup *setup, int argument_count, char **arguments) {
	current_setup = setup;
	/* An update moves the program, so its path is read before one can */
	find_program_path();
	set_application_identity(&setup->identity);
	start_session_log(setup->identity.slug);
	start_language(setup->identity.slug, setup->read_language ? setup->read_language() : "");
	note_startup_moment("Program started");
	g_autoptr(AdwApplication) application = adw_application_new(setup->identity.id, G_APPLICATION_HANDLES_OPEN);
	g_signal_connect(application, "startup", G_CALLBACK(start_up), NULL);
	g_signal_connect(application, "activate", G_CALLBACK(setup->activate), NULL);
	if (setup->open)
		g_signal_connect(application, "open", G_CALLBACK(setup->open), NULL);
	g_signal_connect(application, "handle-local-options", G_CALLBACK(handle_local_options), NULL);
	static const GOptionEntry VERSION_OPTION[] = {
		{"version", 'v', 0, G_OPTION_ARG_NONE, NULL, N_("Print the version"), NULL},
		G_OPTION_ENTRY_NULL,
	};
	add_options(G_APPLICATION(application), VERSION_OPTION);
	if (setup->options)
		add_options(G_APPLICATION(application), setup->options);
	if (setup->parameter_summary)
		g_application_set_option_context_parameter_string(G_APPLICATION(application), gettext(setup->parameter_summary));
	int status = g_application_run(G_APPLICATION(application), argument_count, arguments);
	finish_saving();
	stop_session_log();
	if (is_restarting)
		start_anew();
	return status;
}


static gboolean has_noted_startup;


static gboolean note_frame_moment(gpointer window) {
	if (!has_noted_startup)
		note_startup_moment("First frame");
	has_noted_startup = TRUE;
	watch_frame_rate(window);
	return G_SOURCE_REMOVE;
}


/* A window can be shown again, such as from the tray, which is not part of starting up, so it is watched once */
static void note_window_shown(GtkWidget *window, gpointer mark) {
	if (!has_noted_startup)
		note_startup_moment("Window shown");
	run_after_frame(window, note_frame_moment, window, NULL);
	g_signal_handlers_disconnect_by_data(window, mark);
}


void watch_window_frames(GtkWidget *window) {
	static const char WATCH_MARK[] = "watching-window-frames";
	if (!has_noted_startup)
		note_startup_moment("Window created");
	g_signal_connect(window, "map", G_CALLBACK(note_window_shown), (gpointer)WATCH_MARK);
}
