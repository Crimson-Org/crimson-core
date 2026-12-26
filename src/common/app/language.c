#include <langinfo.h>
#include <locale.h>
#include <string.h>

#include <gtk/gtk.h>
#include <glib/gi18n.h>

#include "common/app/language.h"

#define ENGLISH "en"
static GStrv computer_languages, computer_variables;


/* The locale without a language is English too */
static gboolean speaks(const char *locale, const char *language) {
	g_auto(GStrv) parts = g_strsplit_set(locale, "_.@", 2);

	return g_str_equal(parts[0], language) || (g_str_equal(locale, "C") && g_str_equal(language, ENGLISH));
}


/* The folders that may hold the texts. A build and an archive have share beside the program, and an install beside the
 * program's folder */
static GPtrArray *list_data_folders(void) {
	GPtrArray *folders = g_ptr_array_new_with_free_func(g_free);
	g_autofree char *program = g_file_read_link("/proc/self/exe", NULL);

	if (program) {
		g_autofree char *folder = g_path_get_dirname(program), *prefix = g_path_get_dirname(folder);
		g_ptr_array_add(folders, g_build_filename(folder, "share", NULL));
		g_ptr_array_add(folders, g_build_filename(prefix, "share", NULL));
	}
	g_ptr_array_add(folders, g_strdup(g_get_user_data_dir()));
	for (const char *const *folder = g_get_system_data_dirs(); *folder; folder++)
		g_ptr_array_add(folders, g_strdup(*folder));
	return folders;
}


/* Finds the texts in this language, and tells whether there are any. Only then do they get used, since gettext skips
 * English for the next language of the user */
static gboolean load_texts(const char *slug, const char *language) {
	g_autoptr(GPtrArray) folders = list_data_folders();
	g_autofree char *name = g_strconcat(slug, ".mo", NULL);

	for (guint index = 0; index < folders->len; index++) {
		g_autofree char *languages = g_build_filename(folders->pdata[index], "locale", NULL);
		g_autofree char *texts = g_build_filename(languages, language, "LC_MESSAGES", name, NULL);
		if (g_file_test(texts, G_FILE_TEST_IS_REGULAR)) {
			bindtextdomain(slug, languages);
			bind_textdomain_codeset(slug, "UTF-8");
			textdomain(slug);
			return TRUE;
		}
	}
	return FALSE;
}


/* The language that the texts are in from now on. The user's list goes on to other languages after English, which needs
 * no file */
static const char *choose_language(const char *slug) {
	for (const char *const *name = g_get_language_names(); *name && !speaks(*name, ENGLISH); name++) {
		if (load_texts(slug, *name))
			return *name;
	}
	return ENGLISH;
}


static int find_first_weekday(void) {
	const guint STARTS_ON_MONDAY = 19971201;
	guint start = (guint)(guintptr)nl_langinfo(_NL_TIME_WEEK_1STDAY);
	int day = nl_langinfo(_NL_TIME_FIRST_WEEKDAY)[0];

	return (day - 1 + (start == STARTS_ON_MONDAY ? 1 : 0)) % 7;
}


/* The formats of the computer may be in another language than its texts. The days and months then come from a locale in
 * the language of the texts, if possible one where the week starts on the same day */
static void match_dates(const char *language) {
	g_autofree char *messages = g_strdup(setlocale(LC_MESSAGES, NULL));
	/* Translators: a locale in your language, such as de_DE.UTF-8, best of a country where the week starts on Monday */
	const char *const LOCALES[] = {messages, _("en_GB.UTF-8"), "C"};
	const char *first = NULL;
	int weekday = find_first_weekday();

	if (speaks(setlocale(LC_TIME, NULL), language))
		return;
	for (guint index = 0; index < G_N_ELEMENTS(LOCALES); index++) {
		if (!speaks(LOCALES[index], language) || !setlocale(LC_TIME, LOCALES[index]))
			continue;
		if (find_first_weekday() == weekday)
			return;
		first = first ? first : LOCALES[index];
	}
	setlocale(LC_TIME, first ? first : "C");
}


/* Gettext translates nothing in the locale without a language, while any other one will do */
static void set_language(const char *language) {
	g_setenv(LANGUAGE_VARIABLE, language, TRUE);
	if (speaks(setlocale(LC_MESSAGES, NULL), "C"))
		setlocale(LC_MESSAGES, "en_US.UTF-8");
}


const char *const *get_computer_languages(void) {
	return (const char *const *)computer_languages;
}


GStrv list_computer_variables(void) {
	const char *language = g_environ_getenv(computer_variables, LANGUAGE_VARIABLE);
	GStrv variables = g_get_environ();

	return language ? g_environ_setenv(variables, LANGUAGE_VARIABLE, language, TRUE)
		: g_environ_unsetenv(variables, LANGUAGE_VARIABLE);
}


static int compare_codes(gconstpointer one, gconstpointer other) {
	return strcmp(*(const char *const *)one, *(const char *const *)other);
}


GStrv list_program_languages(const char *slug) {
	g_autoptr(GPtrArray) folders = list_data_folders();
	GPtrArray *languages = g_ptr_array_new_null_terminated(0, g_free, TRUE);
	g_autofree char *name = g_strconcat(slug, ".mo", NULL);

	g_ptr_array_add(languages, g_strdup(ENGLISH));
	for (guint index = 0; index < folders->len; index++) {
		g_autofree char *path = g_build_filename(folders->pdata[index], "locale", NULL);
		g_autoptr(GDir) folder = g_dir_open(path, 0, NULL);
		for (const char *code = folder ? g_dir_read_name(folder) : NULL; code; code = g_dir_read_name(folder)) {
			g_autofree char *texts = g_build_filename(path, code, "LC_MESSAGES", name, NULL);
			if (g_file_test(texts, G_FILE_TEST_IS_REGULAR)
				&& !g_ptr_array_find_with_equal_func(languages, code, g_str_equal, NULL))
				g_ptr_array_add(languages, g_strdup(code));
		}
	}
	g_ptr_array_sort(languages, compare_codes);
	return (GStrv)g_ptr_array_free(languages, FALSE);
}


void start_language(const char *slug, const char *chosen) {
	gtk_disable_setlocale();
	setlocale(LC_ALL, "");
	computer_languages = g_strdupv((GStrv)g_get_language_names());
	computer_variables = g_get_environ();
	if (*chosen)
		set_language(chosen);
	g_auto(GStrv) parts = g_strsplit_set(choose_language(slug), "_.@", 2);
	match_dates(parts[0]);
}
