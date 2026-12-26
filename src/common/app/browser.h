#pragma once

#include <glib.h>

/* Shows the address in the browser of the computer, which starts in its own language, and calls failed when it did not
 * open */
void open_in_browser(const char *address, void (*failed)(gpointer data), gpointer data);
