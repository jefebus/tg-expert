/*
    tg
    Copyright (C) 2015 Marcello Mamino
    Copyright (C) 2026 jefebus

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License version 2 as
    published by the Free Software Foundation.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License along
    with this program; if not, write to the Free Software Foundation, Inc.,
    51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA.
*/

/* The start of the graphical program: translations and the command line. Apart from
 * interface.c so that the tests of the window (tests/ui_*.c) link it with their own main(). */

#include "interface_internal.h"

/* Folder with translations for the user's languages, or NULL. Debug builds
 * prefer po/locale, followed by LOCALEDIR and the system data folders. */
static gchar *find_locale_dir(void)
{
	const gchar *const *langs = g_get_language_names();
	const gchar *const *data_dirs = g_get_system_data_dirs();
	int n = 0;
	while(data_dirs[n])
		n++;
	gchar **dirs = g_new0(gchar *, n + 3);
	int k = 0;
#ifdef DEBUG
	dirs[k++] = g_strdup("po/locale"); // built by make in the source tree
#endif
	dirs[k++] = g_strdup(LOCALEDIR);
	for(int i = 0; i < n; i++)
		dirs[k++] = g_build_filename(data_dirs[i], "locale", NULL);
	gchar *found = NULL;
	for(int d = 0; d < k && !found; d++) {
		if(!dirs[d][0]) continue;
		for(const gchar *const *l = langs; *l && !found; l++) {
			gchar *mo = g_strconcat(PACKAGE, ".mo", NULL);
			gchar *path = g_build_filename(dirs[d], *l, "LC_MESSAGES", mo, NULL);
			if(g_file_test(path, G_FILE_TEST_IS_REGULAR)) found = g_strdup(dirs[d]);
			g_free(path);
			g_free(mo);
		}
	}
	g_strfreev(dirs);
	return found;
}

/* Interface text in the system language. Only the message category follows
 * the system: numbers keep the C locale, so the decimal separator is always
 * '.', on screen and in the .tgj files, which are parsed with scanf. That is
 * also why GTK is told not to set the locale itself. */
static void setup_translations(void)
{
	gtk_disable_setlocale();
	setlocale(LC_MESSAGES, "");
	gchar *dir = find_locale_dir();
	if(dir) {
		bindtextdomain(PACKAGE, dir);
		bind_textdomain_codeset(PACKAGE, "UTF-8");
		textdomain(PACKAGE);
		debug("Translations from %s\n", dir);
		g_free(dir);
	}
}

/**
 * @brief Start the graphical application.
 *
 * Configures interface translations, handles the debug-only test mode and the
 * recording speed option, then creates and runs the GTK application
 * (interface_application_new()), whose callbacks initialize the window, open
 * requested files, and release application state on shutdown.
 * @param argc Number of command-line arguments.
 * @param argv Command-line arguments.
 * @return GTK application exit status.
 */
int main(int argc, char **argv)
{
	setup_translations();

#ifdef DEBUG
	if(argc > 1 && !strcmp("test", argv[1])) {
		testing = 1;
		argv++;
		argc--;
	}
#endif
	/* --max-speed: recordings given on the command line are analysed as
	 * fast as possible instead of in real time (TG-07) */
	for(int i = 1; i < argc; i++) {
		if(!strcmp(argv[i], "--max-speed")) {
			audio_file_set_max_speed(1);
			memmove(argv + i, argv + i + 1, (argc - i) * sizeof(*argv));
			argc--;
			break;
		}
	}

	GtkApplication *app = interface_application_new();
	int ret = g_application_run(G_APPLICATION(app), argc, argv);
	g_object_unref(app);

	debug("Interface exited with status %d\n", ret);

	return ret;
}
