#include "common/widgets/menu-opening.h"


static gboolean pop_up_whole_menu(gpointer popover) {
	if (gtk_widget_get_parent(popover))
		gtk_popover_popup(GTK_POPOVER(popover));
	return G_SOURCE_REMOVE;
}


/* GTK adds the lines between a menu's sections from the main loop, at the default priority, and a menu that is
 * measured before that has to scroll */
void pop_up_menu(GtkWidget *popover) {
	g_idle_add_full(G_PRIORITY_DEFAULT_IDLE, pop_up_whole_menu, g_object_ref(popover), g_object_unref);
}
