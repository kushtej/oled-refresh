// SPDX-License-Identifier: MIT
/*
 * Saved preferences, autostart, and GNOME Quick Settings integration.
 */

#include "oled-refresh.h"

#include <glib/gstdio.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char *
settings_path(void)
{
	return g_build_filename(g_get_user_config_dir(), CONFIG_NAME, NULL);
}

static const char *
color_key(enum color_id color)
{
	switch (color) {
	case COLOR_RED:
		return "red";
	case COLOR_GREEN:
		return "green";
	case COLOR_BLUE:
		return "blue";
	case COLOR_BLACK:
	default:
		return "black";
	}
}

static const char *
timer_key(enum timer_id timer)
{
	switch (timer) {
	case TIMER_MANUAL:
		return "manual";
	case TIMER_5:
		return "5";
	case TIMER_10:
		return "10";
	case TIMER_CUSTOM:
		return "custom";
	case TIMER_30:
	default:
		return "30";
	}
}

static enum color_id
parse_color(const char *value)
{
	if (g_strcmp0(value, "red") == 0)
		return COLOR_RED;
	if (g_strcmp0(value, "green") == 0)
		return COLOR_GREEN;
	if (g_strcmp0(value, "blue") == 0)
		return COLOR_BLUE;
	return COLOR_BLACK;
}

static enum timer_id
parse_timer(const char *value)
{
	if (g_strcmp0(value, "manual") == 0)
		return TIMER_MANUAL;
	if (g_strcmp0(value, "5") == 0)
		return TIMER_5;
	if (g_strcmp0(value, "10") == 0)
		return TIMER_10;
	if (g_strcmp0(value, "custom") == 0)
		return TIMER_CUSTOM;
	return TIMER_30;
}

int
clamp_custom_minutes(int minutes)
{
	if (minutes < CUSTOM_MIN_MINUTES)
		return CUSTOM_MIN_MINUTES;
	if (minutes > CUSTOM_MAX_MINUTES)
		return CUSTOM_MAX_MINUTES;
	return minutes;
}

/*
 * Read ~/.config/oled-refresh.conf. A missing file leaves the defaults
 * in place. Unknown keys are ignored.
 */
void
load_settings(void)
{
	char *path = settings_path();
	char *contents = NULL;
	char **lines;
	int i;

	app.keep_in_dock = FALSE;
	app.keep_in_settings = TRUE;
	if (!g_file_get_contents(path, &contents, NULL, NULL)) {
		g_free(path);
		return;
	}

	/* A saved file is authoritative, including an explicit off state. */
	app.keep_in_settings = FALSE;

	lines = g_strsplit(contents, "\n", -1);
	for (i = 0; lines[i]; i++) {
		char *line = lines[i];
		char *eq = strchr(line, '=');
		const char *value;

		if (!eq)
			continue;
		*eq = '\0';
		value = eq + 1;
		if (g_strcmp0(line, "keep_in_dock") == 0)
			app.keep_in_dock = g_strcmp0(value, "true") == 0;
		else if (g_strcmp0(line, "keep_in_settings") == 0)
			app.keep_in_settings = g_strcmp0(value, "true") == 0;
		else if (g_strcmp0(line, "color") == 0)
			app.color = parse_color(value);
		else if (g_strcmp0(line, "timer") == 0)
			app.timer = parse_timer(value);
		else if (g_strcmp0(line, "custom_minutes") == 0)
			app.custom_minutes = clamp_custom_minutes(atoi(value));
	}

	g_strfreev(lines);
	g_free(contents);
	g_free(path);
}

void
save_settings(void)
{
	char *path = settings_path();
	char *contents;

	/* Avoid writing defaults before the launcher has applied the UI. */
	if (!app.ui_ready) {
		g_free(path);
		return;
	}

	contents = g_strdup_printf(
		"keep_in_dock=%s\n"
		"keep_in_settings=%s\n"
		"color=%s\n"
		"timer=%s\n"
		"custom_minutes=%d\n",
		app.keep_in_dock ? "true" : "false",
		app.keep_in_settings ? "true" : "false",
		color_key(app.color),
		timer_key(app.timer),
		app.custom_minutes);
	g_file_set_contents(path, contents, -1, NULL);
	g_free(contents);
	g_free(path);
}

gboolean
keeps_running(void)
{
	return app.keep_in_dock || app.keep_in_settings;
}

static char *
autostart_path(void)
{
	return g_build_filename(g_get_user_config_dir(), "autostart",
				DESKTOP_ID, NULL);
}

static void
set_autostart(gboolean enabled)
{
	char *path = autostart_path();
	char *dir = g_path_get_dirname(path);

	if (enabled) {
		const char *contents =
			"[Desktop Entry]\n"
			"Type=Application\n"
			"Name=OLED Refresh\n"
			"Exec=oled-refresh --background\n"
			"Icon=oled-refresh\n"
			"X-GNOME-Autostart-enabled=true\n";

		g_mkdir_with_parents(dir, 0755);
		g_file_set_contents(path, contents, -1, NULL);
	} else {
		g_remove(path);
	}

	g_free(dir);
	g_free(path);
}

/*
 * Enable the packaged GNOME Shell extension. The tile itself still
 * appears only after the next login, which is why the launcher asks
 * the user to sign out the first time this option is turned on.
 */
static void
enable_settings_extension(void)
{
	GSettingsSchemaSource *source = g_settings_schema_source_get_default();
	GSettingsSchema *schema;
	GSettings *settings;
	gchar **extensions;
	GPtrArray *updated;
	gboolean found = FALSE;
	int i;

	if (!source)
		return;
	schema = g_settings_schema_source_lookup(source, "org.gnome.shell", TRUE);
	if (!schema)
		return;
	g_settings_schema_unref(schema);

	settings = g_settings_new("org.gnome.shell");
	extensions = g_settings_get_strv(settings, "enabled-extensions");
	updated = g_ptr_array_new();

	for (i = 0; extensions[i]; i++) {
		if (g_strcmp0(extensions[i], EXTENSION_UUID) == 0)
			found = TRUE;
		g_ptr_array_add(updated, extensions[i]);
	}
	if (!found) {
		g_ptr_array_add(updated, (gpointer)EXTENSION_UUID);
		g_ptr_array_add(updated, NULL);
		g_settings_set_strv(settings, "enabled-extensions",
				    (const gchar * const *)updated->pdata);
		g_settings_sync();
	}

	g_ptr_array_free(updated, FALSE);
	g_strfreev(extensions);
	g_object_unref(settings);
}

/*
 * Drop a leftover user copy of the extension. GNOME prefers
 * ~/.local/share over /usr/share, so an old local install would hide
 * the packaged files after an update.
 */
static void
drop_user_extension_override(void)
{
	char *dir = g_build_filename(g_get_user_data_dir(), "gnome-shell",
				     "extensions", EXTENSION_UUID, NULL);
	char *meta = g_build_filename(dir, "metadata.json", NULL);
	char *js = g_build_filename(dir, "extension.js", NULL);

	g_remove(meta);
	g_remove(js);
	g_rmdir(dir);

	g_free(js);
	g_free(meta);
	g_free(dir);
}

static void
update_dock_hint(void)
{
	if (!app.launcher)
		return;
	gtk_window_set_skip_taskbar_hint(GTK_WINDOW(app.launcher),
					 !app.keep_in_dock);
}

/*
 * Keep the process alive when dock or settings integration is enabled,
 * and write the matching autostart entry.
 */
void
apply_background_mode(void)
{
	if (keeps_running()) {
		if (!app.app_held) {
			g_application_hold(G_APPLICATION(app.app));
			app.app_held = TRUE;
		}
		set_autostart(TRUE);
	} else {
		set_autostart(FALSE);
		if (app.app_held) {
			g_application_release(G_APPLICATION(app.app));
			app.app_held = FALSE;
		}
	}

	update_dock_hint();
	drop_user_extension_override();
	if (app.keep_in_settings)
		enable_settings_extension();

	save_settings();
}
