#include "common/widgets/last-look.h"

#define LOOK "last-look"


/* GTK drops the drawing of a widget once anything in it has to be drawn again, such as a blinking text cursor, so a
 * paintable made only then is empty */
void follow_look(GtkWidget *widget) {
	if (!g_object_get_data(G_OBJECT(widget), LOOK))
		g_object_set_data_full(G_OBJECT(widget), LOOK, gtk_widget_paintable_new(widget), g_object_unref);
}


GdkPaintable *get_last_look(GtkWidget *widget) {
	return gdk_paintable_get_current_image(g_object_get_data(G_OBJECT(widget), LOOK));
}
