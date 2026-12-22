#pragma once

#include <glib.h>

/* The command line flag the login entry starts the program with, so it opens hidden in the tray */
#define HIDDEN_FLAG "hidden"

/* Writes or removes the desktop's login entry for the program, pointing at the program as it runs now, such as its
 * AppImage, since an installed copy can move when it updates */
void apply_autostart(gboolean starts_at_login);
