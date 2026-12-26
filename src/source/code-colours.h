#pragma once

#include <gtksourceview/gtksource.h>

/* Lets every code view choose the themes as style schemes, also after their files change */
void share_themes(void);
/* The language with a name that people write, such as "python", "py" or "bash", or NULL */
GtkSourceLanguage *find_code_language(const char *name);
/* Colours the text of the label as code in the theme in use, also after the theme changes. A text view would lay out too
 * late to be measured */
void colour_code(GtkLabel *label, GtkSourceLanguage *language);
