#pragma once

#include <glib.h>

/* The folders that may hold the files of the program, such as its texts, best first. A build and an archive have share
 * beside the program, and an install beside the program's folder */
GPtrArray *list_data_folders(void);

/* The path of a file in data/ of the project, such as "fonts/Name.ttf", or NULL when it is missing */
char *find_data_file(const char *name);
