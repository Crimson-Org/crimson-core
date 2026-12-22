#include "common/window/navigation.h"

/* Mouse buttons eight and nine are the side buttons that browsers use for back and forward */
#define BACK_BUTTON 8
#define FORWARD_BUTTON 9


static void press_side_button(GtkGestureClick *click, int presses, double x, double y, const char *action) {
	gtk_gesture_set_state(GTK_GESTURE(click), GTK_EVENT_SEQUENCE_CLAIMED);
	gtk_widget_activate_action(gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(click)), action, NULL);
}


static void add_side_button(GtkWidget *window, guint button, const char *action) {
	GtkGesture *click = gtk_gesture_click_new();

	gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(click), button);
	gtk_event_controller_set_propagation_phase(GTK_EVENT_CONTROLLER(click), GTK_PHASE_CAPTURE);
	g_signal_connect_data(click, "pressed", G_CALLBACK(press_side_button), g_strdup(action),
		(GClosureNotify)(void (*)(void))g_free, 0);
	gtk_widget_add_controller(window, GTK_EVENT_CONTROLLER(click));
}


void add_mouse_navigation(GtkWidget *window, const char *back_action, const char *forward_action) {
	add_side_button(window, BACK_BUTTON, back_action);
	if (forward_action)
		add_side_button(window, FORWARD_BUTTON, forward_action);
}
