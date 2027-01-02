#include <adwaita.h>

#include "common/widgets/search-title.h"

#define SEARCH_SLIDE_MS 260


static gboolean is_open(SearchTitle *search_title) {
	return gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(search_title->button));
}


static void toggle_search(GtkToggleButton *button, SearchTitle *search_title) {
	gboolean is_opening = is_open(search_title);

	/* The list of results changes with the stack, and the keyboard has to leave it before that */
	g_object_freeze_notify(G_OBJECT(search_title->stack));
	gtk_stack_set_transition_type(GTK_STACK(search_title->stack), is_opening ? GTK_STACK_TRANSITION_TYPE_SLIDE_LEFT
		: GTK_STACK_TRANSITION_TYPE_SLIDE_RIGHT);
	gtk_stack_set_visible_child_name(GTK_STACK(search_title->stack), is_opening ? "search" : "title");
	/* The search field fills the header, while the title keeps its own width so the header can centre it */
	gtk_widget_set_hexpand(search_title->stack, is_opening);
	if (is_opening)
		gtk_widget_grab_focus(search_title->search);
	else
		gtk_editable_set_text(GTK_EDITABLE(search_title->search), "");
	g_object_thaw_notify(G_OBJECT(search_title->stack));
}


static void close_search(SearchTitle *search_title) {
	gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(search_title->button), FALSE);
}


static void stop_search(GtkSearchEntry *entry, SearchTitle *search_title) {
	close_search(search_title);
}


static void follow_text(GtkEditable *search, SearchTitle *search_title) {
	if (*gtk_editable_get_text(search) && !is_open(search_title))
		gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(search_title->button), TRUE);
}


/* Down goes to what was found, past anything between it and the field */
static gboolean press_key(GtkEventControllerKey *keys, guint key, guint code, GdkModifierType state, SearchTitle *search_title) {
	if ((key != GDK_KEY_Down && key != GDK_KEY_KP_Down) || !search_title->results)
		return GDK_EVENT_PROPAGATE;
	return gtk_widget_child_focus(search_title->results, GTK_DIR_DOWN);
}


static gboolean is_within(GtkWidget *widget, GtkWidget *area) {
	return area && widget && (widget == area || gtk_widget_is_ancestor(widget, area));
}


/* An empty search closes once the keyboard goes elsewhere in the window, which a dialog over it is not */
static gboolean check_focus(gpointer stack) {
	SearchTitle *search_title = g_object_get_data(G_OBJECT(stack), "search-title");
	GtkRoot *root = gtk_widget_get_root(stack);
	GtkWidget *focus = root ? gtk_root_get_focus(root) : NULL;

	if (!root || !is_open(search_title) || *gtk_editable_get_text(GTK_EDITABLE(search_title->search)))
		return G_SOURCE_REMOVE;
	if (!focus || gtk_widget_get_ancestor(focus, ADW_TYPE_DIALOG))
		return G_SOURCE_REMOVE;
	if (!is_within(focus, search_title->search) && !is_within(focus, search_title->results))
		close_search(search_title);
	return G_SOURCE_REMOVE;
}


/* One click may move the keyboard twice, such as to a page and back to the results, so only its last place counts */
static void follow_focus(GtkRoot *root, GParamSpec *spec, GtkWidget *stack) {
	g_idle_add_full(G_PRIORITY_HIGH_IDLE, check_focus, g_object_ref(stack), g_object_unref);
}


static void watch_focus(GtkWidget *search, SearchTitle *search_title) {
	g_signal_connect_object(gtk_widget_get_root(search), "notify::focus-widget", G_CALLBACK(follow_focus),
		search_title->stack, 0);
}


static void stop_watching_focus(GtkWidget *search, SearchTitle *search_title) {
	g_signal_handlers_disconnect_by_data(gtk_widget_get_root(search), search_title->stack);
}


SearchTitle *create_search_title(GtkWidget *title, const char *name) {
	SearchTitle *search_title = g_new0(SearchTitle, 1);
	GtkEventController *keys = gtk_event_controller_key_new();

	search_title->search = gtk_search_entry_new();
	gtk_search_entry_set_placeholder_text(GTK_SEARCH_ENTRY(search_title->search), name);
	gtk_widget_set_hexpand(search_title->search, TRUE);
	gtk_widget_add_css_class(search_title->search, "title-search");
	g_signal_connect(search_title->search, "stop-search", G_CALLBACK(stop_search), search_title);
	g_signal_connect(search_title->search, "changed", G_CALLBACK(follow_text), search_title);
	g_signal_connect(keys, "key-pressed", G_CALLBACK(press_key), search_title);
	gtk_widget_add_controller(search_title->search, keys);
	g_signal_connect(search_title->search, "realize", G_CALLBACK(watch_focus), search_title);
	g_signal_connect(search_title->search, "unrealize", G_CALLBACK(stop_watching_focus), search_title);

	search_title->stack = gtk_stack_new();
	gtk_stack_set_transition_duration(GTK_STACK(search_title->stack), SEARCH_SLIDE_MS);
	gtk_stack_set_hhomogeneous(GTK_STACK(search_title->stack), FALSE);
	gtk_stack_add_named(GTK_STACK(search_title->stack), title, "title");
	gtk_stack_add_named(GTK_STACK(search_title->stack), search_title->search, "search");
	g_object_set_data_full(G_OBJECT(search_title->stack), "search-title", search_title, g_free);

	search_title->button = gtk_toggle_button_new();
	gtk_button_set_icon_name(GTK_BUTTON(search_title->button), "system-search-symbolic");
	gtk_widget_set_tooltip_text(search_title->button, name);
	/* Clicking the button must not first pull focus from the field, which would close it only for the click to
	 * open it again */
	gtk_widget_set_focus_on_click(search_title->button, FALSE);
	/* The button keeps its own square size in a taller title bar, rather than stretching to its height */
	gtk_widget_set_valign(search_title->button, GTK_ALIGN_CENTER);
	g_signal_connect(search_title->button, "toggled", G_CALLBACK(toggle_search), search_title);
	return search_title;
}


void open_search_title(SearchTitle *search_title) {
	gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(search_title->button), TRUE);
	gtk_widget_grab_focus(search_title->search);
	/* Typing replaces the last search */
	gtk_editable_select_region(GTK_EDITABLE(search_title->search), 0, -1);
}
