#include "common/app/data-files.h"
#include "common/app/identity.h"


GPtrArray *list_data_folders(void) {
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


char *find_data_file(const char *name) {
	g_autoptr(GPtrArray) folders = list_data_folders();

	for (guint index = 0; index < folders->len; index++) {
		g_autofree char *path = g_build_filename(folders->pdata[index], get_application_identity()->id, name, NULL);
		if (g_file_test(path, G_FILE_TEST_IS_REGULAR))
			return g_steal_pointer(&path);
	}
	return NULL;
}
