#pragma once

#include <gtk/gtk.h>

/* Remembers how the widget last looked on the screen from now on, for get_last_look */
void follow_look(GtkWidget *widget);
/* A still image of how the followed widget last looked, also while it waits to be drawn again. The caller frees it */
GdkPaintable *get_last_look(GtkWidget *widget);
