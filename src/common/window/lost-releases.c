#include "common/window/lost-releases.h"


static void remember_press(GtkGestureClick *click, int presses, double x, double y, GWeakRef *pressed) {
	GtkWidget *window = gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(click));
	GtkWidget *widget = gtk_widget_pick(window, x, y, GTK_PICK_DEFAULT);

	/* The edge that resizes a window lies just outside its content */
	g_weak_ref_set(pressed, widget ? widget : window);
}


static void reset_gestures(GtkWidget *widget) {
	g_autoptr(GListModel) controllers = gtk_widget_observe_controllers(widget);

	for (guint index = 0; index < g_list_model_get_n_items(controllers); index++) {
		g_autoptr(GtkEventController) controller = g_list_model_get_item(controllers, index);
		if (GTK_IS_GESTURE(controller))
			gtk_event_controller_reset(controller);
	}
}


/* The mouse only enters a window with no button held, so a press from before is over */
static void let_go(GtkEventControllerMotion *motion, double x, double y, GWeakRef *pressed) {
	g_autoptr(GtkWidget) widget = g_weak_ref_get(pressed);

	g_weak_ref_set(pressed, NULL);
	for (GtkWidget *holder = widget; holder; holder = gtk_widget_get_parent(holder))
		reset_gestures(holder);
}


static void free_pressed(gpointer pressed) {
	g_weak_ref_clear(pressed);
	g_free(pressed);
}


static void follow_window(GtkApplication *application, GtkWindow *window, gpointer data) {
	GtkGesture *click = gtk_gesture_click_new();
	GtkEventController *motion = gtk_event_controller_motion_new();
	GWeakRef *pressed = g_new(GWeakRef, 1);

	g_weak_ref_init(pressed, NULL);
	g_object_set_data_full(G_OBJECT(window), "pressed", pressed, free_pressed);
	gtk_event_controller_set_propagation_phase(GTK_EVENT_CONTROLLER(click), GTK_PHASE_CAPTURE);
	g_signal_connect(click, "pressed", G_CALLBACK(remember_press), pressed);
	g_signal_connect(motion, "enter", G_CALLBACK(let_go), pressed);
	gtk_widget_add_controller(GTK_WIDGET(window), GTK_EVENT_CONTROLLER(click));
	gtk_widget_add_controller(GTK_WIDGET(window), motion);
}


void let_go_of_lost_presses(GtkApplication *application) {
	g_signal_connect(application, "window-added", G_CALLBACK(follow_window), NULL);
}
