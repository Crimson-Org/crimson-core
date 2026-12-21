#pragma once

#include <gtk/gtk.h>

typedef enum {
	STYLE_SYSTEM,
	STYLE_LIGHT,
	STYLE_DARK,
} AppStyle;

/* The style and the theme for each style that the user chose, where a theme of NULL is the default */
typedef struct {
	AppStyle style;
	char *light_theme, *dark_theme;
} AppLook;

/* The titles of the look's rows, in the app's own words */
typedef struct {
	const char *style, *follow_system, *light, *dark, *light_theme, *dark_theme;
} AppLookTexts;

typedef void (*AppLookChangedFunction)(gpointer data);

void read_app_look(AppLook *look, GKeyFile *file, const char *group);
void write_app_look(const AppLook *look, GKeyFile *file, const char *group);
void copy_app_look(AppLook *copy, const AppLook *source);
void clear_app_look(AppLook *look);
/* Colours the window and title bars of all windows with the look */
void apply_app_look(const AppLook *look);
/* Adds a row for the style and one for each style's theme, which write the choice into the look and then call
 * changed, when it is not NULL */
void add_app_look_rows(GtkWidget *group, AppLook *look, const AppLookTexts *texts, AppLookChangedFunction changed,
	gpointer data);
