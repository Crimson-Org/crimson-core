#include "common/widgets/last-look.h"
#include "common/widgets/still-page.h"


static void follow_shown_page(GtkStack *stack) {
	GtkWidget *shown = gtk_stack_get_visible_child(stack);

	if (shown)
		follow_look(shown);
}


GtkWidget *add_still_page(GtkWidget *stack) {
	GtkWidget *page = gtk_picture_new();

	/* Never stretched, since what is beside the stack may slide in or out at the same time and change its width */
	gtk_picture_set_content_fit(GTK_PICTURE(page), GTK_CONTENT_FIT_COVER);
	gtk_stack_add_child(GTK_STACK(stack), page);
	g_signal_connect(stack, "notify::visible-child", G_CALLBACK(follow_shown_page), NULL);
	follow_shown_page(GTK_STACK(stack));
	return page;
}


void hold_still(GtkWidget *stack, GtkWidget *still_page) {
	GtkStack *pages = GTK_STACK(stack);
	GtkWidget *shown = gtk_stack_get_visible_child(pages);
	GtkAlign place = gtk_widget_get_halign(shown);
	g_autoptr(GdkPaintable) still = get_last_look(shown);

	gtk_widget_set_halign(still_page, place == GTK_ALIGN_FILL ? GTK_ALIGN_START : place);
	gtk_widget_set_valign(still_page, gtk_widget_get_valign(shown));
	gtk_picture_set_paintable(GTK_PICTURE(still_page), still);
	gtk_stack_set_transition_type(pages, GTK_STACK_TRANSITION_TYPE_NONE);
	gtk_stack_set_visible_child(pages, still_page);
}
