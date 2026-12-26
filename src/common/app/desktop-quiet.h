#pragma once

#include <gio/gio.h>

/* Learns whether the user turned on Do Not Disturb, and follows it from then on. Runs once the application has started */
void watch_desktop_quiet(void);
/* The desktop hides notifications, so nothing should sound either */
gboolean is_desktop_quiet(void);
