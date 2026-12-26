#pragma once

#include <glib.h>

/* The command line flag the login entry starts the program with, so it opens hidden in the tray */
#define HIDDEN_FLAG "hidden"

/* Where the program can be started from again, also after an update, or NULL */
const char *find_program_path(void);

/* Writes or removes the desktop's login entry for the program, pointing at the program as it runs now, such as its
 * AppImage, since an installed copy can move when it updates */
void apply_autostart(gboolean starts_at_login);
