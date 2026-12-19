// SPDX-License-Identifier: MIT
/*
 * OLED Refresh
 *
 * GTK application entry point. Parses the command line used by the
 * desktop file, dock actions, and Quick Settings tile, then hands off
 * to the launcher or a fullscreen session.
 */

#include "oled-refresh.h"

#include <string.h>

struct oled_app app;

gboolean opt_start_hidden;
gboolean opt_start_now;
gboolean opt_open_now;
gboolean opt_close_now;
gboolean opt_from_settings;
gboolean opt_preset;

static void
activate(GtkApplication *gtk_app, gpointer data)
{
	(void)data;

	if (app.launcher) {
		if (opt_close_now) {
			opt_close_now = FALSE;
			if (app.session)
				end_session();
			g_application_quit(G_APPLICATION(app.app));
			return;
		}
		if (opt_start_now) {
			opt_start_now = FALSE;
			if (opt_preset) {
				opt_preset = FALSE;
				start_preset_session();
			} else {
				start_saved_session();
			}
			return;
		}
		app.started_from_settings = FALSE;
		present_launcher();
		opt_open_now = FALSE;
		return;
	}

	memset(&app, 0, sizeof(app));
	app.app = gtk_app;
	app.color = COLOR_BLACK;
	app.timer = TIMER_30;
	app.custom_minutes = 60;
	app.start_hidden = opt_start_hidden || opt_start_now;
	app.started_from_settings = opt_from_settings;
	app.exit_after_session = opt_preset;
	load_settings();

	apply_css();
	build_launcher(gtk_app);

	app.ui_ready = TRUE;
	apply_background_mode();
	hold_suspend();

	if (opt_close_now) {
		opt_close_now = FALSE;
		g_application_quit(G_APPLICATION(app.app));
		return;
	}

	gtk_widget_show_all(app.launcher);
	update_custom_controls();
	update_settings_hint();

	if (opt_start_now) {
		opt_start_now = FALSE;
		if (opt_preset) {
			opt_preset = FALSE;
			start_preset_session();
		} else {
			start_saved_session();
		}
		return;
	}

	if (app.start_hidden && keeps_running() && !opt_open_now)
		gtk_widget_hide(app.launcher);
}

static int
on_command_line(GApplication *gtk_app, GApplicationCommandLine *cmdline,
		gpointer data)
{
	int argc = 0;
	char **argv = g_application_command_line_get_arguments(cmdline, &argc);
	int i;

	(void)data;

	opt_start_hidden = FALSE;
	opt_start_now = FALSE;
	opt_open_now = FALSE;
	opt_close_now = FALSE;
	opt_from_settings = FALSE;
	opt_preset = FALSE;

	for (i = 1; i < argc; i++) {
		if (g_strcmp0(argv[i], "--background") == 0) {
			opt_start_hidden = TRUE;
		} else if (g_strcmp0(argv[i], "--start") == 0) {
			opt_start_now = TRUE;
			opt_from_settings = TRUE;
		} else if (g_strcmp0(argv[i], "--preset") == 0) {
			opt_start_now = TRUE;
			opt_from_settings = TRUE;
			opt_preset = TRUE;
		} else if (g_strcmp0(argv[i], "--open") == 0) {
			opt_open_now = TRUE;
		} else if (g_strcmp0(argv[i], "--close") == 0) {
			opt_close_now = TRUE;
		}
	}
	g_strfreev(argv);

	if (opt_close_now && !app.launcher) {
		opt_close_now = FALSE;
		return 0;
	}

	g_application_activate(gtk_app);
	return 0;
}

int
main(int argc, char **argv)
{
	GtkApplication *gtk_app;
	int status;

	g_set_prgname(APP_ID);
	gtk_app = gtk_application_new(APP_ID, G_APPLICATION_HANDLES_COMMAND_LINE);
	g_signal_connect(gtk_app, "activate", G_CALLBACK(activate), NULL);
	g_signal_connect(gtk_app, "command-line", G_CALLBACK(on_command_line),
			 NULL);
	status = g_application_run(G_APPLICATION(gtk_app), argc, argv);
	g_object_unref(gtk_app);
	return status;
}
