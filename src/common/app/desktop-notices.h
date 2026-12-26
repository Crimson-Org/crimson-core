#pragma once

#include <gio/gio.h>

/* Something to tell the user about on the desktop. Each action is one of the application, such as "app.open-chat" */
typedef struct {
	/* A later one with this ID takes its place. The body may be empty */
	const char *id, *title, *body;
	/* What it belongs to together with others, such as a chat, or NULL */
	const char *group;
	/* What a click and the button act on, such as the ID of a chat, or NULL */
	const char *target;
	const char *open_action;
	/* What the button says, or NULL for none */
	const char *button, *button_action;
	/* What the button of the field to write in says, or NULL for none. Only some desktops have such a field, such as KDE */
	const char *reply;
	/* It takes "(vs)": the reply_target, and what the user wrote */
	const char *reply_action;
	GVariant *reply_target;
} DesktopNotice;

/* Asks what the desktop's notifications can do, ahead of the first one */
void prepare_desktop_notices(void);
void send_desktop_notice(const DesktopNotice *notice);
void withdraw_desktop_notice(const char *id);
/* Takes away those of the group, or all of them for NULL */
void withdraw_desktop_notices(const char *group);
