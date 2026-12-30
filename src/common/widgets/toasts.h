#pragma once

#include <adwaita.h>

/* Dismisses the message before this one, so an answer never waits for older ones to go */
void replace_last_message(AdwToast *toast);
/* A message that shows its whole text as it is, on as many lines as the window needs, in place of the one before it */
AdwToast *create_message_toast(const char *text);
/* The same whose text does the action once clicked. Takes the target when it is floating */
AdwToast *create_link_toast(const char *text, const char *action, GVariant *target);
