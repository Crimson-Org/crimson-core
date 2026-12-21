#include "common/widgets/search-title.h"

#define SEARCH_SLIDE_MS 260


static gboolean is_open(SearchTitle *search_title) {
	return gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(search_title->button));
}


static void toggle_search(GtkToggleButton *button, SearchTitle *search_title) {
	gboolean is_opening = is_open(search_title);

	gtk_stack_set_transition_type(GTK_STACK(search_title->stack), is_opening ? GTK_STACK_TRANSITION_TYPE_SLIDE_LEFT
		: GTK_STACK_TRANSITION_TYPE_SLIDE_RIGHT);
	gtk_stack_set_visible_child_name(GTK_STACK(search_title->stack), is_opening ? "search" : "title");
	/* The search field fills the header, while the title keeps its own width so the header can centre it */
	gtk_widget_set_hexpand(search_title->stack, is_opening);
	if (is_opening)
		gtk_widget_grab_focus(search_title->search);
	else
		gtk_editable_set_text(GTK_EDITABLE(search_title->search), "");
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


static void leave_search(GtkEventControllerFocus *focus, SearchTitle *search_title) {
	if (!*gtk_editable_get_text(GTK_EDITABLE(search_title->search)))
		close_search(search_title);
}


SearchTitle *create_search_title(GtkWidget *title, const char *name) {
	SearchTitle *search_title = g_new(SearchTitle, 1);
	GtkEventController *focus = gtk_event_controller_focus_new();

	search_title->search = gtk_search_entry_new();
	gtk_search_entry_set_placeholder_text(GTK_SEARCH_ENTRY(search_title->search), name);
	gtk_widget_set_hexpand(search_title->search, TRUE);
	gtk_widget_add_css_class(search_title->search, "title-search");
	g_signal_connect(search_title->search, "stop-search", G_CALLBACK(stop_search), search_title);
	g_signal_connect(search_title->search, "changed", G_CALLBACK(follow_text), search_title);
	g_signal_connect(focus, "leave", G_CALLBACK(leave_search), search_title);
	gtk_widget_add_controller(search_title->search, focus);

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
}
