#include "common/widgets/sidebar-width.h"

/* The handle is this wide, half over the sidebar and half over the content */
#define HANDLE_PIXELS 6

/* One split view's handle, the limits it keeps to and where a drag started */
typedef struct {
	/* An AdwOverlaySplitView or panes, which clears itself here when it goes */
	GtkWidget *split;
	GtkWidget *handle;
	int width, minimum, maximum, drag_start;
	gboolean is_dragging;
	SidebarResized resized;
	gpointer data;
} SidebarHandle;


static void set_width(SidebarHandle *sidebar, int width) {
	sidebar->width = CLAMP(width, sidebar->minimum, sidebar->maximum);
	if (ADW_IS_OVERLAY_SPLIT_VIEW(sidebar->split)) {
		adw_overlay_split_view_set_min_sidebar_width(ADW_OVERLAY_SPLIT_VIEW(sidebar->split), sidebar->width);
		adw_overlay_split_view_set_max_sidebar_width(ADW_OVERLAY_SPLIT_VIEW(sidebar->split), sidebar->width);
	} else {
		crimson_panes_set_sidebar_width(CRIMSON_PANES(sidebar->split), sidebar->width);
	}
}


static int get_shown_width(SidebarHandle *sidebar) {
	return ADW_IS_OVERLAY_SPLIT_VIEW(sidebar->split) ? sidebar->width
		: crimson_panes_get_sidebar_width(CRIMSON_PANES(sidebar->split));
}


static gboolean place_handle(GtkOverlay *overlay, GtkWidget *handle, GdkRectangle *place, SidebarHandle *sidebar) {
	int width = gtk_widget_get_width(sidebar->split), x = get_shown_width(sidebar) - HANDLE_PIXELS / 2;

	if (gtk_widget_get_direction(handle) == GTK_TEXT_DIR_RTL)
		x = width - x - HANDLE_PIXELS;
	*place = (GdkRectangle){x, 0, HANDLE_PIXELS, gtk_widget_get_height(sidebar->split)};
	return TRUE;
}


/* A collapsed sidebar lies over the content, is hidden or fills the window as its own page, so only a docked one
 * can be dragged */
static void update_handle(SidebarHandle *sidebar) {
	if (ADW_IS_OVERLAY_SPLIT_VIEW(sidebar->split)) {
		AdwOverlaySplitView *split = ADW_OVERLAY_SPLIT_VIEW(sidebar->split);
		gtk_widget_set_visible(sidebar->handle, !adw_overlay_split_view_get_collapsed(split)
			&& adw_overlay_split_view_get_show_sidebar(split));
	} else {
		gtk_widget_set_visible(sidebar->handle, !crimson_panes_get_collapsed(CRIMSON_PANES(sidebar->split)));
	}
}


/* The drag is watched on the overlay, which stays put, since the handle moves under the pointer as the sidebar
 * resizes and offsets measured on it would fall behind; it only starts on the handle itself */
static void start_drag(GtkGestureDrag *drag, double x, double y, SidebarHandle *sidebar) {
	GtkWidget *overlay = gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(drag));
	graphene_rect_t bounds;
	gboolean is_on_handle = gtk_widget_get_visible(sidebar->handle)
		&& gtk_widget_compute_bounds(sidebar->handle, overlay, &bounds)
		&& graphene_rect_contains_point(&bounds, &GRAPHENE_POINT_INIT((float)x, (float)y));
	if (!is_on_handle) {
		gtk_gesture_set_state(GTK_GESTURE(drag), GTK_EVENT_SEQUENCE_DENIED);
		return;
	}
	gtk_gesture_set_state(GTK_GESTURE(drag), GTK_EVENT_SEQUENCE_CLAIMED);
	sidebar->drag_start = get_shown_width(sidebar);
	sidebar->is_dragging = TRUE;
}


static void follow_drag(GtkGestureDrag *drag, double x, double y, SidebarHandle *sidebar) {
	if (!sidebar->is_dragging)
		return;
	gboolean is_right_to_left = gtk_widget_get_direction(sidebar->handle) == GTK_TEXT_DIR_RTL;
	set_width(sidebar, sidebar->drag_start + (int)(is_right_to_left ? -x : x));
}


/* A press that was not on the handle ends too, which is no resize */
static void end_drag(GtkGestureDrag *drag, double x, double y, SidebarHandle *sidebar) {
	gboolean has_resized = sidebar->is_dragging && sidebar->width != sidebar->drag_start;
	sidebar->is_dragging = FALSE;
	if (has_resized && sidebar->resized)
		sidebar->resized(sidebar->width, sidebar->data);
}


static void free_handle(gpointer data) {
	SidebarHandle *sidebar = data;
	if (sidebar->split) {
		g_signal_handlers_disconnect_by_data(sidebar->split, sidebar);
		g_object_remove_weak_pointer(G_OBJECT(sidebar->split), (gpointer *)&sidebar->split);
	}
	g_free(sidebar);
}


static GtkWidget *attach_handle(GtkWidget *split, int width, int minimum, int maximum, SidebarResized resized,
	gpointer data) {
	SidebarHandle *sidebar = g_new0(SidebarHandle, 1);
	*sidebar = (SidebarHandle){split, gtk_box_new(GTK_ORIENTATION_VERTICAL, 0), width, minimum, maximum, 0, FALSE,
		resized, data};
	gtk_widget_set_cursor_from_name(sidebar->handle, "col-resize");
	gtk_widget_add_css_class(sidebar->handle, "sidebar-handle");
	GtkGesture *drag = gtk_gesture_drag_new();
	g_signal_connect(drag, "drag-begin", G_CALLBACK(start_drag), sidebar);
	g_signal_connect(drag, "drag-update", G_CALLBACK(follow_drag), sidebar);
	g_signal_connect(drag, "drag-end", G_CALLBACK(end_drag), sidebar);
	GtkWidget *overlay = gtk_overlay_new();
	gtk_event_controller_set_propagation_phase(GTK_EVENT_CONTROLLER(drag), GTK_PHASE_CAPTURE);
	gtk_widget_add_controller(overlay, GTK_EVENT_CONTROLLER(drag));
	gtk_overlay_set_child(GTK_OVERLAY(overlay), GTK_WIDGET(split));
	gtk_overlay_add_overlay(GTK_OVERLAY(overlay), sidebar->handle);
	g_signal_connect(overlay, "get-child-position", G_CALLBACK(place_handle), sidebar);
	g_object_set_data_full(G_OBJECT(overlay), "sidebar-handle", sidebar, free_handle);
	g_object_add_weak_pointer(G_OBJECT(split), (gpointer *)&sidebar->split);
	g_signal_connect_swapped(split, "notify::collapsed", G_CALLBACK(update_handle), sidebar);
	if (ADW_IS_OVERLAY_SPLIT_VIEW(split))
		g_signal_connect_swapped(split, "notify::show-sidebar", G_CALLBACK(update_handle), sidebar);
	set_width(sidebar, width);
	update_handle(sidebar);
	return overlay;
}


GtkWidget *add_sidebar_handle(AdwOverlaySplitView *split, int width, int minimum, int maximum,
	SidebarResized resized, gpointer data) {
	return attach_handle(GTK_WIDGET(split), width, minimum, maximum, resized, data);
}


GtkWidget *add_panes_sidebar_handle(CrimsonPanes *panes, int width, int minimum, int maximum, SidebarResized resized,
	gpointer data) {
	return attach_handle(GTK_WIDGET(panes), width, minimum, maximum, resized, data);
}
