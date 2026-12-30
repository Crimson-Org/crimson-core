#pragma once

#include <gtk/gtk.h>

/* Called when a row was dropped at another place, with its place before and after. The caller moves the row itself */
typedef void (*RowMoved)(guint from, guint to, gpointer data);

/* Lets the user drag the rows of the list to another place. A line marks the gap that the row would land in, and the
 * scrolled window around the list scrolls while the pointer is near its edge. Letting go of a row where it lies picks it */
void allow_row_drag(GtkListBox *list, RowMoved moved, gpointer data);
