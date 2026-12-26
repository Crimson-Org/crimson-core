#include <adwaita.h>

#include "common/themes/themes.h"
#include "source/code-colours.h"

/* The buffer that colours the text of a label */
#define CODE "code"
#define THEMES_FOLDER "resource://" BUNDLED_THEMES_RESOURCE


GtkSourceLanguage *find_code_language(const char *name) {
	/* What GtkSourceView does not know */
	static const char *const OTHER_NAMES[][2] = {{"bash", "sh"}, {"console", "sh"}, {"csharp", "c-sharp"}, {"golang", "go"},
		{"jsonc", "json"}, {"objectivec", "objc"}, {"shell", "sh"}, {"zsh", "sh"}};
	GtkSourceLanguageManager *manager = gtk_source_language_manager_get_default();
	g_autofree char *id = g_ascii_strdown(name, -1), *file = g_strconcat("code.", id, NULL);

	for (guint index = 0; index < G_N_ELEMENTS(OTHER_NAMES); index++)
		if (g_str_equal(id, OTHER_NAMES[index][0]))
			g_set_str(&id, OTHER_NAMES[index][1]);
	GtkSourceLanguage *language = gtk_source_language_manager_get_language(manager, id);
	if (!language)
		language = gtk_source_language_manager_guess_language(manager, file, NULL);
	for (const char *const *ids = gtk_source_language_manager_get_language_ids(manager); !language && *ids; ids++) {
		GtkSourceLanguage *known = gtk_source_language_manager_get_language(manager, *ids);
		if (g_ascii_strcasecmp(gtk_source_language_get_name(known), id) == 0)
			language = known;
	}
	return language;
}


static void read_changed_schemes(gboolean has_read_files, gpointer data) {
	if (has_read_files)
		gtk_source_style_scheme_manager_force_rescan(data);
}


void share_themes(void) {
	GtkSourceStyleSchemeManager *schemes = gtk_source_style_scheme_manager_get_default();
	const char *const *folders = gtk_source_style_scheme_manager_get_search_path(schemes);

	if (g_strv_contains(folders, THEMES_FOLDER))
		return;
	gtk_source_style_scheme_manager_append_search_path(schemes, THEMES_FOLDER);
	watch_themes(read_changed_schemes, schemes);
}


static void follow_theme(gboolean has_read_files, gpointer data) {
	GtkSourceStyleSchemeManager *schemes = gtk_source_style_scheme_manager_get_default();

	gtk_source_buffer_set_style_scheme(data, gtk_source_style_scheme_manager_get_scheme(schemes, get_theme_id()));
}


/* An empty buffer whose scheme is always the theme in use, for the other buffers to follow */
static GtkSourceBuffer *get_themed_buffer(void) {
	static GtkSourceBuffer *themed;

	if (!themed) {
		themed = gtk_source_buffer_new(NULL);
		share_themes();
		watch_themes(follow_theme, themed);
		follow_theme(FALSE, themed);
	}
	return themed;
}


static void add_attribute(PangoAttrList *looks, PangoAttribute *attribute, guint start, guint end) {
	attribute->start_index = start;
	attribute->end_index = end;
	pango_attr_list_insert(looks, attribute);
}


/* A tag that comes later counts for more, as in a text view */
static void add_tag(PangoAttrList *looks, GtkTextTag *tag, guint start, guint end) {
	gboolean has_colour, has_weight, has_style;
	g_autoptr(GdkRGBA) colour = NULL;
	PangoStyle style;
	int weight;

	g_object_get(tag, "foreground-set", &has_colour, "foreground-rgba", &colour, "weight-set", &has_weight, "weight",
		&weight, "style-set", &has_style, "style", &style, NULL);
	if (has_colour && colour)
		add_attribute(looks, pango_attr_foreground_new((guint16)(colour->red * G_MAXUINT16),
			(guint16)(colour->green * G_MAXUINT16), (guint16)(colour->blue * G_MAXUINT16)), start, end);
	if (has_weight)
		add_attribute(looks, pango_attr_weight_new((PangoWeight)weight), start, end);
	if (has_style)
		add_attribute(looks, pango_attr_style_new(style), start, end);
}


static void show_colours(GtkLabel *label) {
	GtkTextBuffer *code = g_object_get_data(G_OBJECT(label), CODE);
	g_autoptr(PangoAttrList) looks = pango_attr_list_new();
	GtkTextIter start, end;
	guint start_index = 0;

	for (gtk_text_buffer_get_start_iter(code, &start); !gtk_text_iter_is_end(&start); start = end) {
		g_autoptr(GSList) tags = gtk_text_iter_get_tags(&start);
		end = start;
		if (!gtk_text_iter_forward_to_tag_toggle(&end, NULL))
			gtk_text_iter_forward_to_end(&end);
		g_autofree char *part = gtk_text_iter_get_slice(&start, &end);
		guint end_index = start_index + (guint)strlen(part);
		for (GSList *tag = tags; tag; tag = tag->next)
			add_tag(looks, tag->data, start_index, end_index);
		start_index = end_index;
	}
	gtk_label_set_attributes(label, looks);
}


/* A part of the code has its colours once a view asks for them, and a label is not one */
static void show_read_part(GtkSourceBuffer *code, GtkTextIter *start, GtkTextIter *end, GtkLabel *label) {
	gtk_source_buffer_ensure_highlight(code, start, end);
	show_colours(label);
}


/* The time that GtkSourceView takes grows with the square of the length of a line */
static gboolean has_long_line(const char *code) {
	const gsize LONGEST = 500;

	for (gsize length; *code; code += length + (code[length] != '\0'))
		if ((length = strcspn(code, "\n")) > LONGEST)
			return TRUE;
	return FALSE;
}


/* A language reads its rules again for each buffer, which takes up to 25 ms, unless another buffer has them */
static void keep_rules(GtkSourceLanguage *language) {
	if (!g_object_get_data(G_OBJECT(language), CODE))
		g_object_set_data_full(G_OBJECT(language), CODE, gtk_source_buffer_new_with_language(language), g_object_unref);
}


void colour_code(GtkLabel *label, GtkSourceLanguage *language) {
	const char *text = gtk_label_get_text(label);

	if (has_long_line(text))
		return;
	keep_rules(language);
	GtkSourceBuffer *code = gtk_source_buffer_new_with_language(language);
	gtk_source_buffer_set_highlight_matching_brackets(code, FALSE);
	gtk_text_buffer_set_text(GTK_TEXT_BUFFER(code), text, -1);
	g_object_set_data_full(G_OBJECT(label), CODE, code, g_object_unref);
	g_object_bind_property(get_themed_buffer(), "style-scheme", code, "style-scheme", G_BINDING_SYNC_CREATE);
	/* The colours come before the next frame, or once the rules are read */
	g_signal_connect_object(code, "highlight-updated", G_CALLBACK(show_read_part), label, G_CONNECT_DEFAULT);
	g_signal_connect_object(code, "notify::style-scheme", G_CALLBACK(show_colours), label, G_CONNECT_SWAPPED);
}
