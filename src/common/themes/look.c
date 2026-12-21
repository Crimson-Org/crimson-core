#include <adwaita.h>

#include "common/storage/key-store.h"
#include "common/themes/look.h"
#include "common/themes/themes.h"

/* What a row changes, and whom it tells */
typedef struct {
	AppLook *look;
	char **theme;
	AppLookChangedFunction changed;
	gpointer data;
} AppLookRow;


void read_app_look(AppLook *look, GKeyFile *file, const char *group) {
	look->style = (AppStyle)read_key_integer(file, group, "style", STYLE_SYSTEM, STYLE_SYSTEM, STYLE_DARK);
	g_free(look->light_theme);
	look->light_theme = g_key_file_get_string(file, group, "light-theme", NULL);
	g_free(look->dark_theme);
	look->dark_theme = g_key_file_get_string(file, group, "dark-theme", NULL);
}


void write_app_look(const AppLook *look, GKeyFile *file, const char *group) {
	g_key_file_set_integer(file, group, "style", look->style);
	g_key_file_set_string(file, group, "light-theme", look->light_theme ? look->light_theme : DEFAULT_LIGHT_THEME);
	g_key_file_set_string(file, group, "dark-theme", look->dark_theme ? look->dark_theme : DEFAULT_DARK_THEME);
}


void copy_app_look(AppLook *copy, const AppLook *source) {
	copy->style = source->style;
	copy->light_theme = g_strdup(source->light_theme);
	copy->dark_theme = g_strdup(source->dark_theme);
}


void clear_app_look(AppLook *look) {
	g_clear_pointer(&look->light_theme, g_free);
	g_clear_pointer(&look->dark_theme, g_free);
}


void apply_app_look(const AppLook *look) {
	static const AdwColorScheme SCHEMES[] = {
		[STYLE_SYSTEM] = ADW_COLOR_SCHEME_DEFAULT,
		[STYLE_LIGHT] = ADW_COLOR_SCHEME_FORCE_LIGHT,
		[STYLE_DARK] = ADW_COLOR_SCHEME_FORCE_DARK,
	};

	adw_style_manager_set_color_scheme(adw_style_manager_get_default(), SCHEMES[look->style]);
	use_themes(look->light_theme, look->dark_theme, THEME_WINDOW | THEME_TITLE_BAR);
}


static AppLookRow *create_app_look_row(AppLook *look, char **theme, AppLookChangedFunction changed, gpointer data) {
	AppLookRow *row = g_new(AppLookRow, 1);

	*row = (AppLookRow){look, theme, changed, data};
	return row;
}


static void free_app_look_row(gpointer row, GClosure *closure) {
	g_free(row);
}


static void tell_change(AppLookRow *row) {
	if (row->changed)
		row->changed(row->data);
}


static void change_style(AdwComboRow *combo, GParamSpec *spec, AppLookRow *row) {
	row->look->style = (AppStyle)adw_combo_row_get_selected(combo);
	tell_change(row);
}


static void change_theme(AdwComboRow *combo, GParamSpec *spec, AppLookRow *row) {
	const char *const *ids = g_object_get_data(G_OBJECT(combo), "theme-ids");

	g_free(*row->theme);
	*row->theme = g_strdup(ids[adw_combo_row_get_selected(combo)]);
	tell_change(row);
}


/* Rows never wrap, even in the narrowest window, and cut off what does not fit instead */
static GtkWidget *create_combo_row(const char *title, GListModel *choices, guint selected) {
	GtkWidget *combo = adw_combo_row_new();

	adw_action_row_set_title_lines(ADW_ACTION_ROW(combo), 1);
	adw_action_row_set_subtitle_lines(ADW_ACTION_ROW(combo), 1);
	adw_preferences_row_set_title(ADW_PREFERENCES_ROW(combo), title);
	adw_combo_row_set_model(ADW_COMBO_ROW(combo), choices);
	adw_combo_row_set_selected(ADW_COMBO_ROW(combo), selected);
	return combo;
}


/* Lists every theme by name with the one in use for that style picked. The row keeps its own ids, since the theme
 * list is read again when a theme file changes */
static void add_theme_row(GtkWidget *group, const char *title, AppLookRow *row, const char *fallback) {
	g_autoptr(GPtrArray) themes = list_themes();
	g_autoptr(GtkStringList) names = gtk_string_list_new(NULL);
	char **ids = g_new0(char *, themes->len + 1);
	guint selected = 0;

	for (guint index = 0; index < themes->len; index++) {
		const Theme *listed = g_ptr_array_index(themes, index);
		gtk_string_list_append(names, listed->name);
		ids[index] = g_strdup(listed->id);
		if (g_strcmp0(listed->id, *row->theme ? *row->theme : fallback) == 0)
			selected = index;
	}
	GtkWidget *combo = create_combo_row(title, G_LIST_MODEL(names), selected);
	g_object_set_data_full(G_OBJECT(combo), "theme-ids", ids, (GDestroyNotify)g_strfreev);
	g_signal_connect_data(combo, "notify::selected", G_CALLBACK(change_theme), row, free_app_look_row, 0);
	adw_preferences_group_add(ADW_PREFERENCES_GROUP(group), combo);
}


void add_app_look_rows(GtkWidget *group, AppLook *look, const AppLookTexts *texts, AppLookChangedFunction changed,
	gpointer data) {
	const char *const styles[] = {texts->follow_system, texts->light, texts->dark, NULL};
	g_autoptr(GtkStringList) names = gtk_string_list_new(styles);
	GtkWidget *style = create_combo_row(texts->style, G_LIST_MODEL(names), look->style);

	g_signal_connect_data(style, "notify::selected", G_CALLBACK(change_style),
		create_app_look_row(look, NULL, changed, data), free_app_look_row, 0);
	adw_preferences_group_add(ADW_PREFERENCES_GROUP(group), style);
	add_theme_row(group, texts->light_theme, create_app_look_row(look, &look->light_theme, changed, data),
		DEFAULT_LIGHT_THEME);
	add_theme_row(group, texts->dark_theme, create_app_look_row(look, &look->dark_theme, changed, data),
		DEFAULT_DARK_THEME);
}
