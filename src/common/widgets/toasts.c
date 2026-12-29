#include "common/widgets/toasts.h"


/* A toast cuts off its own title where the window is narrow, and takes its height from the width that the title would like,
 * so the title never likes more than a toast leaves it in a window of 360 pixels, the narrowest that libadwaita supports */
static GtkWidget *create_wrapped_title(const char *text) {
	const int WIDEST = 260;
	GtkWidget *title = gtk_label_new(text), *clamp = adw_clamp_new();

	gtk_label_set_wrap(GTK_LABEL(title), TRUE);
	gtk_label_set_wrap_mode(GTK_LABEL(title), PANGO_WRAP_WORD_CHAR);
	gtk_label_set_natural_wrap_mode(GTK_LABEL(title), GTK_NATURAL_WRAP_NONE);
	gtk_label_set_justify(GTK_LABEL(title), GTK_JUSTIFY_CENTER);
	gtk_widget_add_css_class(title, "heading");
	adw_clamp_set_unit(ADW_CLAMP(clamp), ADW_LENGTH_UNIT_PX);
	adw_clamp_set_maximum_size(ADW_CLAMP(clamp), WIDEST);
	adw_clamp_set_tightening_threshold(ADW_CLAMP(clamp), WIDEST);
	adw_clamp_set_child(ADW_CLAMP(clamp), title);
	return clamp;
}


void replace_last_message(AdwToast *toast) {
	static AdwToast *last;

	if (last)
		adw_toast_dismiss(last);
	g_set_weak_pointer(&last, toast);
}


AdwToast *create_message_toast(const char *text) {
	AdwToast *toast = adw_toast_new("");

	adw_toast_set_custom_title(toast, create_wrapped_title(text));
	replace_last_message(toast);
	return toast;
}
