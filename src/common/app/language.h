#pragma once

#include <glib.h>

/* GTK and gettext read it each time they look for a text */
#define LANGUAGE_VARIABLE "LANGUAGE"

/* Puts the texts of the program in the chosen language, such as "sv", or in the first one of the computer when that is
 * empty. English stands in for a language that share/locale lacks. Its days and months are in the same language. The slug
 * names the files with the texts. Runs before anything reads a text, in the thread that draws the windows */
void start_language(const char *slug, const char *chosen);
/* The language that the texts are in, such as "sv" */
const char *get_text_language(void);
/* The languages that the program with this slug has texts in, by their codes */
GStrv list_program_languages(const char *slug);
/* The languages of the computer, first the one it is set to, whatever language is chosen for the program */
const char *const *get_computer_languages(void);
/* The variables for another program, which gets the language of the computer rather than the chosen one. The caller frees
 * them */
GStrv list_computer_variables(void);
