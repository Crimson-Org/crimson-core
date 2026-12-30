#include "common/widgets/spacing.h"
#include "common/widgets/toasts.h"


/* A toast cuts off its own title where the window is narrow, and takes its height from the width that the title would like,
 * so the title never likes more than a toast leaves it in a window of 360 pixels, the narrowest that libadwaita supports */
static GtkWidget *create_wrapped_title(const char *text, int widest) {
	GtkWidget *title = gtk_label_new(text), *clamp = adw_clamp_new();

	gtk_label_set_wrap(GTK_LABEL(title), TRUE);
	gtk_label_set_wrap_mode(GTK_LABEL(title), PANGO_WRAP_WORD_CHAR);
	gtk_label_set_natural_wrap_mode(GTK_LABEL(title), GTK_NATURAL_WRAP_NONE);
	gtk_label_set_justify(GTK_LABEL(title), GTK_JUSTIFY_CENTER);
	gtk_widget_add_css_class(title, "heading");
	adw_clamp_set_unit(ADW_CLAMP(clamp), ADW_LENGTH_UNIT_PX);
	adw_clamp_set_maximum_size(ADW_CLAMP(clamp), widest);
	adw_clamp_set_tightening_threshold(ADW_CLAMP(clamp), widest);
	adw_clamp_set_child(ADW_CLAMP(clamp), title);
	return clamp;
}


void replace_last_message(AdwToast *toast) {
	static AdwToast *last;

	if (last)
		adw_toast_dismiss(last);
	g_set_weak_pointer(&last, toast);
}


static AdwToast *create_titled_toast(GtkWidget *title) {
	AdwToast *toast = adw_toast_new("");

	adw_toast_set_custom_title(toast, title);
	replace_last_message(toast);
	return toast;
}


AdwToast *create_message_toast(const char *text) {
	const int WIDEST = 260;

	return create_titled_toast(create_wrapped_title(text, WIDEST));
}


/* The toolkit stretches a toast that has a button of its own, so the text is the button */
AdwToast *create_link_toast(const char *text, const char *action, GVariant *target) {
	const int WIDEST = 216;
	GtkWidget *button = gtk_button_new(), *content = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, SPACING_SMALL);
	AdwToast *toast = create_titled_toast(button);

	gtk_box_append(GTK_BOX(content), create_wrapped_title(text, WIDEST));
	gtk_box_append(GTK_BOX(content), gtk_image_new_from_icon_name("go-next-symbolic"));
	gtk_button_set_child(GTK_BUTTON(button), content);
	gtk_widget_add_css_class(button, "flat");
	gtk_accessible_update_property(GTK_ACCESSIBLE(button), GTK_ACCESSIBLE_PROPERTY_LABEL, text, -1);
	gtk_actionable_set_action_name(GTK_ACTIONABLE(button), action);
	gtk_actionable_set_action_target_value(GTK_ACTIONABLE(button), target);
	g_signal_connect_object(button, "clicked", G_CALLBACK(adw_toast_dismiss), toast, G_CONNECT_SWAPPED);
	return toast;
}
