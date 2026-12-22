#pragma once

#include <glib.h>

/* Files that hold sign ins, passwords or logs are for this user only */
#define PRIVATE_FILE_MODE 0600

/* Each kind of file lives in the user's folder for it, under the program name: settings in config, window layout in
 * state, things that can be fetched again in cache, and the user's own collections in data */
char *get_config_file_path(const char *file_name);
char *get_state_file_path(const char *file_name);
char *get_cache_file_path(const char *file_name);
char *get_data_file_path(const char *file_name);

/* Makes a folder only this user can open, with any missing parents, and says whether the folder is there now */
gboolean make_private_folder(const char *path);
/* Lets only this user read and write the file, such as a log or a saved sign in */
void make_file_private(const char *path);
/* Removes the files in a cache folder that were not changed or used for this many days, since a cache would
 * otherwise only grow, and a reader that touches what it uses keeps it */
void remove_old_files(const char *folder, guint days);
/* Marks a cached file as used now, so remove_old_files keeps it */
void mark_file_used(const char *path);

/* Returns an empty file when the path is missing or unreadable, so callers keep their defaults */
GKeyFile *load_key_file(const char *path, GKeyFileFlags flags);
/* Both write the whole file or nothing, and say in the log when they could not. They return at once and write in the
 * order they were asked, since a busy disk may take many seconds and the window must never wait for it */
void save_key_file(GKeyFile *file, const char *path);
/* For files only this user may read from their first byte, such as a saved sign in */
void save_private_key_file(GKeyFile *file, const char *path);
/* Waits until every key file asked for is written, such as before the program ends */
void finish_saving(void);
/* Write bytes or text whole or not at all, making the folder, readable by this user alone when private, and say in
 * the log when they could not. Any thread may call them, so a file can be written away from the window */
gboolean save_file_bytes(const char *path, const void *data, gsize length, gboolean is_private);
gboolean save_text_file(const char *path, const char *text, gboolean is_private);

int read_key_integer(GKeyFile *file, const char *group, const char *key, int fallback, int minimum, int maximum);
gboolean read_key_boolean(GKeyFile *file, const char *group, const char *key, gboolean fallback);
