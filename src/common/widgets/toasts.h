#pragma once

#include <adwaita.h>

/* A message that shows its whole text as it is, on as many lines as the window needs. It takes the place of the one
 * before it, so an answer never waits for older ones to go */
AdwToast *create_message_toast(const char *text);
