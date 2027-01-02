#include <string.h>

#include "common/app/identity.h"
#include "common/app/desktop-notices.h"

#define SERVICE "org.freedesktop.Notifications"
#define SERVICE_PATH "/org/freedesktop/Notifications"
/* The names that the service has for a click on the notification and for its field to write in */
#define CLICK "default"
#define REPLY "inline-reply"
#define APPLICATION_PREFIX "app."

/* A notification that shows, or lies in the desktop's history */
typedef struct {
	char *id, *group, *title, *body, *open_action, *reply, *reply_action;
	char *button_texts[NOTICE_BUTTONS], *button_actions[NOTICE_BUTTONS];
	gboolean stays;
	GVariant *target, *reply_target;
	/* What the desktop calls it, or 0 until it answers and when GTK sent it */
	guint32 number;
	/* Lets the window come to the front after a click */
	char *activation_token;
	/* The desktop has not answered yet, and what happened meanwhile */
	gboolean is_sending, is_changed, is_withdrawn;
	/* It only lies in the history, where a change shows to nobody */
	gboolean has_expired;
} Sent;

/* The desktop's own service, or NULL when it takes no replies. GTK sends the notifications then, as it cannot ask for one */
static GDBusConnection *replying;
static gboolean has_markup;
/* Each Sent by its ID */
static GHashTable *sent_notices;

static void send_to_service(Sent *sent);


static void clear_content(Sent *sent) {
	g_free(sent->group);
	g_free(sent->title);
	g_free(sent->body);
	g_free(sent->open_action);
	for (guint index = 0; index < NOTICE_BUTTONS; index++) {
		g_free(sent->button_texts[index]);
		g_free(sent->button_actions[index]);
	}
	g_free(sent->reply);
	g_free(sent->reply_action);
	g_clear_pointer(&sent->target, g_variant_unref);
	g_clear_pointer(&sent->reply_target, g_variant_unref);
}


static void free_sent(gpointer data) {
	Sent *sent = data;

	clear_content(sent);
	g_free(sent->id);
	g_free(sent->activation_token);
	g_free(sent);
}


static void copy_content(Sent *sent, const DesktopNotice *notice) {
	clear_content(sent);
	sent->group = g_strdup(notice->group);
	sent->title = g_strdup(notice->title);
	sent->body = g_strdup(notice->body);
	sent->open_action = g_strdup(notice->open_action);
	for (guint index = 0; index < NOTICE_BUTTONS; index++) {
		sent->button_texts[index] = g_strdup(notice->buttons[index].text);
		sent->button_actions[index] = g_strdup(notice->buttons[index].action);
	}
	sent->stays = notice->stays;
	sent->reply = g_strdup(notice->reply);
	sent->reply_action = g_strdup(notice->reply_action);
	sent->target = notice->target ? g_variant_ref_sink(g_variant_new_string(notice->target)) : NULL;
	sent->reply_target = notice->reply_target ? g_variant_ref_sink(notice->reply_target) : NULL;
}


static Sent *find_by_number(guint32 number) {
	GHashTableIter iter;
	gpointer sent;

	g_hash_table_iter_init(&iter, sent_notices);
	while (g_hash_table_iter_next(&iter, NULL, &sent)) {
		if (((Sent *)sent)->number == number)
			return sent;
	}
	return NULL;
}


static void close_in_service(guint32 number) {
	g_dbus_connection_call(replying, SERVICE, SERVICE_PATH, SERVICE, "CloseNotification", g_variant_new("(u)", number),
		NULL, G_DBUS_CALL_FLAGS_NONE, -1, NULL, NULL, NULL);
}


static void follow_answer(GObject *connection, GAsyncResult *result, gpointer data) {
	g_autofree char *id = data;
	g_autoptr(GError) error = NULL;
	g_autoptr(GVariant) answer = g_dbus_connection_call_finish(G_DBUS_CONNECTION(connection), result, &error);
	Sent *sent = g_hash_table_lookup(sent_notices, id);

	if (!answer)
		g_message("a notification was not shown: %s", error->message);
	/* The service went away meanwhile */
	if (!sent)
		return;
	sent->is_sending = FALSE;
	if (answer)
		g_variant_get(answer, "(u)", &sent->number);
	if (sent->is_withdrawn)
		withdraw_desktop_notice(id);
	/* One that went into the history while its change was on the way never showed the change */
	else if (sent->is_changed || sent->has_expired)
		send_to_service(sent);
	else if (!sent->number)
		g_hash_table_remove(sent_notices, id);
}


static GVariant *describe_actions(const Sent *sent) {
	GVariantBuilder actions;

	g_variant_builder_init(&actions, G_VARIANT_TYPE_STRING_ARRAY);
	g_variant_builder_add(&actions, "s", CLICK);
	g_variant_builder_add(&actions, "s", "");
	if (sent->reply) {
		g_variant_builder_add(&actions, "s", REPLY);
		g_variant_builder_add(&actions, "s", sent->reply);
	}
	for (guint index = 0; index < NOTICE_BUTTONS; index++) {
		if (!sent->button_texts[index])
			continue;
		g_variant_builder_add(&actions, "s", sent->button_actions[index]);
		g_variant_builder_add(&actions, "s", sent->button_texts[index]);
	}
	return g_variant_builder_end(&actions);
}


static void send_to_service(Sent *sent) {
	const int USUAL_TIME = -1, NO_END = 0;
	const ApplicationIdentity *identity = get_application_identity();
	g_autofree char *escaped = g_markup_escape_text(sent->body, -1);
	GVariantBuilder hints;

	if (sent->has_expired) {
		close_in_service(sent->number);
		sent->number = 0;
	}
	sent->is_sending = TRUE;
	sent->is_changed = sent->has_expired = FALSE;
	g_variant_builder_init(&hints, G_VARIANT_TYPE_VARDICT);
	g_variant_builder_add(&hints, "{sv}", "desktop-entry", g_variant_new_string(identity->id));
	g_dbus_connection_call(replying, SERVICE, SERVICE_PATH, SERVICE, "Notify", g_variant_new("(susss@asa{sv}i)",
		identity->name, sent->number, "", sent->title, has_markup ? escaped : sent->body, describe_actions(sent), &hints,
		sent->stays ? NO_END : USUAL_TIME), G_VARIANT_TYPE("(u)"), G_DBUS_CALL_FLAGS_NONE, -1, NULL, follow_answer, g_strdup(sent->id));
}


/* GTK takes the token from the application's own hooks, as it does for a notification that it sent itself. The action may
 * withdraw the notification, so nothing of it is used after that */
static void activate(const Sent *sent, const char *action, GVariant *parameter) {
	GApplication *application = g_application_get_default();
	GApplicationClass *class = G_APPLICATION_GET_CLASS(application);
	g_autofree char *name = g_strdup(action + strlen(APPLICATION_PREFIX));
	g_autoptr(GVariant) kept = parameter ? g_variant_ref_sink(parameter) : NULL;
	GVariantDict details;

	g_variant_dict_init(&details, NULL);
	if (sent->activation_token) {
		g_variant_dict_insert(&details, "activation-token", "s", sent->activation_token);
		/* Its name on X11 */
		g_variant_dict_insert(&details, "desktop-startup-id", "s", sent->activation_token);
	}
	g_autoptr(GVariant) platform_data = g_variant_ref_sink(g_variant_dict_end(&details));
	class->before_emit(application, platform_data);
	g_action_group_activate_action(G_ACTION_GROUP(application), name, kept);
	class->after_emit(application, platform_data);
}


static gboolean is_button(const Sent *sent, const char *action) {
	for (guint index = 0; index < NOTICE_BUTTONS; index++) {
		if (g_strcmp0(sent->button_actions[index], action) == 0)
			return TRUE;
	}
	return FALSE;
}


static void follow_signal(GDBusConnection *connection, const char *sender, const char *path, const char *interface,
	const char *signal, GVariant *parameters, gpointer data) {
	const guint32 EXPIRED = 1;
	guint32 number, reason;
	const char *text;

	if (g_str_equal(signal, "NotificationClosed") && g_variant_is_of_type(parameters, G_VARIANT_TYPE("(uu)"))) {
		g_variant_get(parameters, "(uu)", &number, &reason);
		Sent *closed = find_by_number(number);
		if (closed && reason == EXPIRED)
			closed->has_expired = TRUE;
		else if (closed && closed->is_sending)
			closed->number = 0;
		else if (closed)
			g_hash_table_remove(sent_notices, closed->id);
		return;
	}
	if (!g_variant_is_of_type(parameters, G_VARIANT_TYPE("(us)")))
		return;
	g_variant_get(parameters, "(u&s)", &number, &text);
	Sent *sent = find_by_number(number);
	if (!sent)
		return;
	if (g_str_equal(signal, "ActivationToken")) {
		g_free(sent->activation_token);
		sent->activation_token = g_strdup(text);
	} else if (g_str_equal(signal, "NotificationReplied") && sent->reply)
		activate(sent, sent->reply_action, g_variant_new("(vs)", sent->reply_target, text));
	else if (g_str_equal(signal, "ActionInvoked") && g_str_equal(text, CLICK))
		activate(sent, sent->open_action, sent->target);
	else if (g_str_equal(signal, "ActionInvoked") && is_button(sent, text))
		activate(sent, text, sent->target);
}


static void learn_capabilities(GObject *object, GAsyncResult *result, gpointer data) {
	GDBusConnection *connection = G_DBUS_CONNECTION(object);
	g_autoptr(GError) error = NULL;
	g_autoptr(GVariant) answer = g_dbus_connection_call_finish(connection, result, &error);
	g_autofree const char **capabilities = NULL;

	if (!answer) {
		g_message("the desktop did not say what its notifications can do: %s", error->message);
		return;
	}
	g_variant_get(answer, "(^a&s)", &capabilities);
	has_markup = g_strv_contains(capabilities, "body-markup");
	replying = g_strv_contains(capabilities, REPLY) ? connection : NULL;
}


static void follow_service(GDBusConnection *connection, const char *name, const char *owner, gpointer data) {
	g_dbus_connection_call(connection, SERVICE, SERVICE_PATH, SERVICE, "GetCapabilities", NULL, G_VARIANT_TYPE("(as)"),
		G_DBUS_CALL_FLAGS_NONE, -1, NULL, learn_capabilities, NULL);
}


static void follow_lost_service(GDBusConnection *connection, const char *name, gpointer data) {
	replying = NULL;
	g_hash_table_remove_all(sent_notices);
}


/* Nobody would take a click or a reply once the application is gone */
static void close_all(GApplication *application) {
	GHashTableIter iter;
	gpointer sent;

	g_hash_table_iter_init(&iter, sent_notices);
	while (g_hash_table_iter_next(&iter, NULL, &sent)) {
		if (replying && ((Sent *)sent)->number)
			close_in_service(((Sent *)sent)->number);
	}
}


void prepare_desktop_notices(void) {
	GApplication *application = g_application_get_default();
	GDBusConnection *bus = g_application_get_dbus_connection(application);

	sent_notices = g_hash_table_new_full(g_str_hash, g_str_equal, NULL, free_sent);
	if (!bus)
		return;
	g_dbus_connection_signal_subscribe(bus, SERVICE, SERVICE, NULL, SERVICE_PATH, NULL, G_DBUS_SIGNAL_FLAGS_NONE,
		follow_signal, NULL, NULL);
	g_bus_watch_name_on_connection(bus, SERVICE, G_BUS_NAME_WATCHER_FLAGS_NONE, follow_service, follow_lost_service, NULL,
		NULL);
	g_signal_connect(application, "shutdown", G_CALLBACK(close_all), NULL);
}


static void send_with_gtk(const DesktopNotice *notice) {
	g_autoptr(GNotification) notification = g_notification_new(notice->title);
	const char *type = notice->target ? "s" : NULL;

	g_notification_set_body(notification, notice->body);
	g_notification_set_default_action_and_target(notification, notice->open_action, type, notice->target);
	for (guint index = 0; index < NOTICE_BUTTONS; index++) {
		const NoticeButton *button = &notice->buttons[index];
		if (button->text)
			g_notification_add_button_with_target(notification, button->text, button->action, type, notice->target);
	}
	/* GNOME shows only an urgent one until somebody closes it */
	if (notice->stays)
		g_notification_set_priority(notification, G_NOTIFICATION_PRIORITY_URGENT);
	g_application_send_notification(g_application_get_default(), notice->id, notification);
}


void send_desktop_notice(const DesktopNotice *notice) {
	Sent *sent = g_hash_table_lookup(sent_notices, notice->id);

	if (!sent) {
		sent = g_new0(Sent, 1);
		sent->id = g_strdup(notice->id);
		g_hash_table_insert(sent_notices, sent->id, sent);
	}
	copy_content(sent, notice);
	sent->is_withdrawn = FALSE;
	if (!replying)
		send_with_gtk(notice);
	/* Its number is not known yet, so the change waits for it rather than show beside the first */
	else if (sent->is_sending)
		sent->is_changed = TRUE;
	else
		send_to_service(sent);
}


void withdraw_desktop_notice(const char *id) {
	Sent *sent = g_hash_table_lookup(sent_notices, id);

	g_application_withdraw_notification(g_application_get_default(), id);
	if (sent && sent->is_sending)
		sent->is_withdrawn = TRUE;
	else if (sent) {
		if (sent->number)
			close_in_service(sent->number);
		g_hash_table_remove(sent_notices, id);
	}
}


void withdraw_desktop_notices(const char *group) {
	g_autoptr(GPtrArray) ids = g_ptr_array_new_with_free_func(g_free);
	GHashTableIter iter;
	gpointer sent;

	g_hash_table_iter_init(&iter, sent_notices);
	while (g_hash_table_iter_next(&iter, NULL, &sent)) {
		if (!group || g_strcmp0(((Sent *)sent)->group, group) == 0)
			g_ptr_array_add(ids, g_strdup(((Sent *)sent)->id));
	}
	for (guint index = 0; index < ids->len; index++)
		withdraw_desktop_notice(ids->pdata[index]);
}
