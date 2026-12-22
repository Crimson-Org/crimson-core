#pragma once

#include <gtk/gtk.h>

/* Moving or resizing a window takes the mouse from the program, which then never hears the button being released. GTK
 * leaves the pressed button waiting for that and skips its next click, so this lets go of it in every window */
void let_go_of_lost_presses(GtkApplication *application);
