#pragma once

#include <gtk/gtk.h>

/* A header's title that its search button swaps for a search field. The field slides in from the button's side,
 * opens by itself when text is put in it, and slides back out once it is left empty */
typedef struct {
	/* The header's title widget, the search field in it and the button for the header's end */
	GtkWidget *stack, *search, *button;
	/* What the search shows, where the user may click without an empty search closing, or NULL */
	GtkWidget *results;
} SearchTitle;

/* The title stack owns the returned struct */
SearchTitle *create_search_title(GtkWidget *title, const char *name);
/* Slides the field open and gives it the keyboard */
void open_search_title(SearchTitle *search_title);
