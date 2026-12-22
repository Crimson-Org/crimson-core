#pragma once

#include <gtk/gtk.h>

/* Moving or resizing a window takes the mouse from the program, which then never hears the button being released.
 * This lets go of that press once the mouse is back, for every window the program opens, so the next click counts */
void let_go_of_lost_presses(GtkApplication *application);
