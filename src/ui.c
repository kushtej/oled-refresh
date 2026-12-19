// SPDX-License-Identifier: MIT
/*
 * Launcher window: color, timer, dock, and Quick Settings options.
 */

#include "oled-refresh.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int
entry_number(GtkWidget *entry)
{
	const char *text;

	if (!entry)
		return 0;
	text = gtk_entry_get_text(GTK_ENTRY(entry));
	if (!text || text[0] == '\0')
		return 0;
	return atoi(text);
}

void
update_custom_controls(void)
{
	char hours[16];
	char mins[16];

	if (!app.custom_box || !app.hour_entry || !app.min_entry ||
	    !app.custom_minus || !app.custom_plus)
		return;

	snprintf(hours, sizeof(hours), "%d", app.custom_minutes / 60);
	snprintf(mins, sizeof(mins), "%d", app.custom_minutes % 60);
	gtk_entry_set_text(GTK_ENTRY(app.hour_entry), hours);
	gtk_entry_set_text(GTK_ENTRY(app.min_entry), mins);
	gtk_widget_set_sensitive(app.custom_minus,
				 app.custom_minutes > CUSTOM_MIN_MINUTES);
	gtk_widget_set_sensitive(app.custom_plus,
				 app.custom_minutes < CUSTOM_MAX_MINUTES);
	gtk_widget_set_visible(app.custom_box, app.timer == TIMER_CUSTOM);
}

void
apply_custom_entry(void)
{
	int hours;
	int mins;

	if (!app.hour_entry || !app.min_entry)
		return;

	hours = entry_number(app.hour_entry);
	mins = entry_number(app.min_entry);
	if (hours < 0)
		hours = 0;
	if (mins < 0)
		mins = 0;
	if (mins > 59)
		mins = 59;
	if (hours > 6)
		hours = 6;
	if (hours == 6)
		mins = 0;

	app.custom_minutes = clamp_custom_minutes(hours * 60 + mins);
	update_custom_controls();
	save_settings();
}

void
present_launcher(void)
{
	if (!app.launcher)
		return;

	/*
	 * show_all is required here. A session started with --start or
	 * --preset never mapped the launcher children, so a plain show
	 * would leave an empty window.
	 */
	gtk_widget_show_all(app.launcher);
	gtk_window_deiconify(GTK_WINDOW(app.launcher));
	gtk_window_present(GTK_WINDOW(app.launcher));
	update_custom_controls();
	update_settings_hint();
}

void
update_settings_hint(void)
{
	gboolean show = app.keep_in_settings;

	if (app.settings_info)
		gtk_widget_set_visible(app.settings_info, show);
	if (app.settings_hint)
		gtk_widget_set_visible(app.settings_hint, show);
}

static void
set_color(enum color_id color)
{
	app.color = color;
	gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(app.color_buttons[color]),
				     TRUE);
}

static void
on_color_toggled(GtkToggleButton *button, gpointer data)
{
	enum color_id color = (enum color_id)GPOINTER_TO_INT(data);

	if (gtk_toggle_button_get_active(button)) {
		app.color = color;
		save_settings();
	}
}

static void
on_timer_toggled(GtkToggleButton *button, gpointer data)
{
	enum timer_id timer = (enum timer_id)GPOINTER_TO_INT(data);

	if (!gtk_toggle_button_get_active(button))
		return;

	app.timer = timer;
	/* The 30 minute OLED refresh is a pure-black rest session. */
	if (timer == TIMER_30)
		set_color(COLOR_BLACK);
	update_custom_controls();
	save_settings();
}

static void
on_custom_minus(GtkButton *button, gpointer data)
{
	(void)button;
	(void)data;
	apply_custom_entry();
	if (app.custom_minutes > CUSTOM_MIN_MINUTES)
		app.custom_minutes -= CUSTOM_STEP_MINUTES;
	app.custom_minutes = clamp_custom_minutes(app.custom_minutes);
	update_custom_controls();
	save_settings();
}

static void
on_custom_plus(GtkButton *button, gpointer data)
{
	(void)button;
	(void)data;
	apply_custom_entry();
	if (app.custom_minutes < CUSTOM_MAX_MINUTES)
		app.custom_minutes += CUSTOM_STEP_MINUTES;
	app.custom_minutes = clamp_custom_minutes(app.custom_minutes);
	update_custom_controls();
	save_settings();
}

static void
on_custom_activate(GtkEntry *entry, gpointer data)
{
	(void)entry;
	(void)data;
	apply_custom_entry();
}

static gboolean
on_custom_focus_out(GtkWidget *widget, GdkEventFocus *event, gpointer data)
{
	(void)widget;
	(void)event;
	(void)data;
	apply_custom_entry();
	return FALSE;
}

static void
on_custom_insert_text(GtkEditable *editable, const char *text, int length,
		      int *position, gpointer data)
{
	int i;

	(void)position;
	(void)data;

	if (length < 0)
		length = (int)strlen(text);

	for (i = 0; i < length; i++) {
		if (!g_ascii_isdigit((guchar)text[i])) {
			g_signal_stop_emission_by_name(editable, "insert-text");
			return;
		}
	}
}

static void
on_dock_toggled(GtkToggleButton *button, gpointer data)
{
	(void)data;
	app.keep_in_dock = gtk_toggle_button_get_active(button);
	save_settings();
	apply_background_mode();
}

static void
on_settings_toggled(GtkToggleButton *button, gpointer data)
{
	(void)data;
	app.keep_in_settings = gtk_toggle_button_get_active(button);
	save_settings();
	apply_background_mode();
	update_settings_hint();
}

static void
on_start(GtkButton *button, gpointer data)
{
	(void)button;
	(void)data;
	start_session();
}

static gboolean
on_launcher_delete(GtkWidget *widget, GdkEvent *event, gpointer data)
{
	(void)widget;
	(void)event;
	(void)data;

	if (keeps_running()) {
		gtk_widget_hide(app.launcher);
		return TRUE;
	}
	return FALSE;
}

static GtkWidget *
make_color_button(const char *label, enum color_id color,
		  GtkWidget *group_member)
{
	GtkWidget *button;

	button = gtk_radio_button_new_with_label_from_widget(
		group_member ? GTK_RADIO_BUTTON(group_member) : NULL, label);
	gtk_toggle_button_set_mode(GTK_TOGGLE_BUTTON(button), FALSE);
	g_signal_connect(button, "toggled", G_CALLBACK(on_color_toggled),
			 GINT_TO_POINTER(color));
	app.color_buttons[color] = button;
	return button;
}

static GtkWidget *
make_timer_button(const char *label, enum timer_id timer,
		  GtkWidget *group_member)
{
	GtkWidget *button;

	button = gtk_radio_button_new_with_label_from_widget(
		group_member ? GTK_RADIO_BUTTON(group_member) : NULL, label);
	g_signal_connect(button, "toggled", G_CALLBACK(on_timer_toggled),
			 GINT_TO_POINTER(timer));
	app.timer_buttons[timer] = button;
	return button;
}

static GtkWidget *
make_section_label(const char *text)
{
	GtkWidget *label = gtk_label_new(text);

	gtk_widget_set_halign(label, GTK_ALIGN_START);
	gtk_style_context_add_class(gtk_widget_get_style_context(label),
				    "section");
	return label;
}

/*
 * Look next to the source tree first so `make && ./build/oled-refresh`
 * works without installing. Fall back to the packaged stylesheet.
 */
static char *
style_path(void)
{
	char *local = g_build_filename("data", STYLE_NAME, NULL);
	char *exe;
	char *exe_dir;
	char *beside_bin;
	char *installed;

	if (g_file_test(local, G_FILE_TEST_EXISTS))
		return local;
	g_free(local);

	exe = g_file_read_link("/proc/self/exe", NULL);
	if (exe) {
		exe_dir = g_path_get_dirname(exe);
		beside_bin = g_build_filename(exe_dir, "..", "data",
					      STYLE_NAME, NULL);
		g_free(exe_dir);
		g_free(exe);
		if (g_file_test(beside_bin, G_FILE_TEST_EXISTS))
			return beside_bin;
		g_free(beside_bin);
	}

	installed = g_build_filename(DATADIR, "oled-refresh", STYLE_NAME, NULL);
	return installed;
}

void
apply_css(void)
{
	GtkCssProvider *provider = gtk_css_provider_new();
	char *path = style_path();
	GError *error = NULL;

	if (!gtk_css_provider_load_from_path(provider, path, &error)) {
		g_warning("failed to load %s: %s", path,
			  error ? error->message : "unknown error");
		g_clear_error(&error);
	}

	gtk_style_context_add_provider_for_screen(
		gdk_screen_get_default(),
		GTK_STYLE_PROVIDER(provider),
		GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	g_object_unref(provider);
	g_free(path);
}

static void
build_custom_row(GtkWidget *root)
{
	app.custom_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
	app.custom_minus = gtk_button_new_with_label("−");
	app.custom_plus = gtk_button_new_with_label("+");
	app.hour_entry = gtk_entry_new();
	app.min_entry = gtk_entry_new();

	gtk_entry_set_alignment(GTK_ENTRY(app.hour_entry), 0.5f);
	gtk_entry_set_alignment(GTK_ENTRY(app.min_entry), 0.5f);
	gtk_entry_set_width_chars(GTK_ENTRY(app.hour_entry), 2);
	gtk_entry_set_width_chars(GTK_ENTRY(app.min_entry), 2);
	gtk_entry_set_max_length(GTK_ENTRY(app.hour_entry), 1);
	gtk_entry_set_max_length(GTK_ENTRY(app.min_entry), 2);
	gtk_entry_set_input_purpose(GTK_ENTRY(app.hour_entry),
				    GTK_INPUT_PURPOSE_DIGITS);
	gtk_entry_set_input_purpose(GTK_ENTRY(app.min_entry),
				    GTK_INPUT_PURPOSE_DIGITS);

	gtk_box_pack_start(GTK_BOX(app.custom_box), app.custom_minus,
			   FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(app.custom_box), app.hour_entry,
			   FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(app.custom_box), gtk_label_new("h"),
			   FALSE, FALSE, 4);
	gtk_box_pack_start(GTK_BOX(app.custom_box), app.min_entry,
			   FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(app.custom_box), gtk_label_new("min"),
			   FALSE, FALSE, 4);
	gtk_box_pack_start(GTK_BOX(app.custom_box), app.custom_plus,
			   FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(root), app.custom_box, FALSE, FALSE, 0);

	g_signal_connect(app.custom_minus, "clicked",
			 G_CALLBACK(on_custom_minus), NULL);
	g_signal_connect(app.custom_plus, "clicked",
			 G_CALLBACK(on_custom_plus), NULL);
	g_signal_connect(app.hour_entry, "activate",
			 G_CALLBACK(on_custom_activate), NULL);
	g_signal_connect(app.min_entry, "activate",
			 G_CALLBACK(on_custom_activate), NULL);
	g_signal_connect(app.hour_entry, "focus-out-event",
			 G_CALLBACK(on_custom_focus_out), NULL);
	g_signal_connect(app.min_entry, "focus-out-event",
			 G_CALLBACK(on_custom_focus_out), NULL);
	g_signal_connect(app.hour_entry, "insert-text",
			 G_CALLBACK(on_custom_insert_text), NULL);
	g_signal_connect(app.min_entry, "insert-text",
			 G_CALLBACK(on_custom_insert_text), NULL);
}

static void
build_settings_row(GtkWidget *root)
{
	GtkWidget *settings_row;
	GtkWidget *info_image;
	const char *settings_help =
		"Adds an OLED tile under Airplane Mode. "
		"Log out and log in the first time so GNOME can load it. "
		"Click the tile to start, or click the arrow to open this app.";

	settings_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
	app.settings_check = gtk_check_button_new_with_label("Show in settings");
	gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(app.settings_check),
				     app.keep_in_settings);
	gtk_widget_set_tooltip_text(app.settings_check, settings_help);
	gtk_box_pack_start(GTK_BOX(settings_row), app.settings_check,
			   FALSE, FALSE, 0);

	info_image = gtk_image_new_from_icon_name("dialog-information-symbolic",
						  GTK_ICON_SIZE_MENU);
	app.settings_info = gtk_button_new();
	gtk_button_set_image(GTK_BUTTON(app.settings_info), info_image);
	gtk_button_set_relief(GTK_BUTTON(app.settings_info), GTK_RELIEF_NONE);
	gtk_widget_set_tooltip_text(app.settings_info, settings_help);
	gtk_widget_set_focus_on_click(app.settings_info, FALSE);
	atk_object_set_name(gtk_widget_get_accessible(app.settings_info),
			    "About Show in settings");
	gtk_style_context_add_class(gtk_widget_get_style_context(app.settings_info),
				    "info");
	gtk_box_pack_start(GTK_BOX(settings_row), app.settings_info,
			   FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(root), settings_row, FALSE, FALSE, 2);
	g_signal_connect(app.settings_check, "toggled",
			 G_CALLBACK(on_settings_toggled), NULL);

	app.settings_hint = gtk_label_new(
		"Log out and log in once so GNOME can add the tile. "
		"Click the tile to start, or the arrow to open this app.");
	gtk_label_set_line_wrap(GTK_LABEL(app.settings_hint), TRUE);
	gtk_label_set_line_wrap_mode(GTK_LABEL(app.settings_hint),
				     PANGO_WRAP_WORD_CHAR);
	gtk_label_set_max_width_chars(GTK_LABEL(app.settings_hint), 46);
	gtk_label_set_xalign(GTK_LABEL(app.settings_hint), 0.0f);
	gtk_widget_set_halign(app.settings_hint, GTK_ALIGN_START);
	gtk_widget_set_margin_start(app.settings_hint, 22);
	gtk_style_context_add_class(gtk_widget_get_style_context(app.settings_hint),
				    "hint");
	gtk_box_pack_start(GTK_BOX(root), app.settings_hint, FALSE, FALSE, 0);
}

void
build_launcher(GtkApplication *gtk_app)
{
	GtkWidget *window;
	GtkWidget *header;
	GtkWidget *root;
	GtkWidget *title;
	GtkWidget *color_row;
	GtkWidget *timer_box;
	GtkWidget *start;
	GtkWidget *red;
	GtkWidget *green;
	GtkWidget *blue;
	GtkWidget *black;
	GtkWidget *manual;
	GtkWidget *t5;
	GtkWidget *t10;
	GtkWidget *t30;
	GtkWidget *custom;

	window = gtk_application_window_new(gtk_app);
	gtk_window_set_title(GTK_WINDOW(window), "OLED Refresh");
	gtk_window_set_icon_name(GTK_WINDOW(window), "oled-refresh");
	gtk_window_set_default_size(GTK_WINDOW(window), 420, 560);
	gtk_window_set_resizable(GTK_WINDOW(window), FALSE);
	gtk_style_context_add_class(gtk_widget_get_style_context(window),
				    "oled-refresh");
	app.launcher = window;
	gtk_container_set_border_width(GTK_CONTAINER(window), 22);
	g_signal_connect(window, "delete-event",
			 G_CALLBACK(on_launcher_delete), NULL);

	header = gtk_header_bar_new();
	gtk_header_bar_set_title(GTK_HEADER_BAR(header), "OLED Refresh");
	gtk_header_bar_set_show_close_button(GTK_HEADER_BAR(header), TRUE);
	gtk_header_bar_set_decoration_layout(GTK_HEADER_BAR(header), NULL);
	gtk_window_set_titlebar(GTK_WINDOW(window), header);

	root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
	gtk_container_add(GTK_CONTAINER(window), root);

	title = gtk_label_new("OLED Refresh");
	gtk_widget_set_halign(title, GTK_ALIGN_START);
	gtk_style_context_add_class(gtk_widget_get_style_context(title), "title");
	gtk_box_pack_start(GTK_BOX(root), title, FALSE, FALSE, 0);

	gtk_box_pack_start(GTK_BOX(root), make_section_label("Color"),
			   FALSE, FALSE, 4);

	color_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
	gtk_box_pack_start(GTK_BOX(root), color_row, FALSE, FALSE, 0);

	red = make_color_button("Red", COLOR_RED, NULL);
	green = make_color_button("Green", COLOR_GREEN, red);
	blue = make_color_button("Blue", COLOR_BLUE, red);
	black = make_color_button("Black", COLOR_BLACK, red);
	gtk_style_context_add_class(gtk_widget_get_style_context(red),
				    "color-red");
	gtk_style_context_add_class(gtk_widget_get_style_context(green),
				    "color-green");
	gtk_style_context_add_class(gtk_widget_get_style_context(blue),
				    "color-blue");
	gtk_style_context_add_class(gtk_widget_get_style_context(black),
				    "color-black");
	gtk_box_pack_start(GTK_BOX(color_row), red, TRUE, TRUE, 0);
	gtk_box_pack_start(GTK_BOX(color_row), green, TRUE, TRUE, 0);
	gtk_box_pack_start(GTK_BOX(color_row), blue, TRUE, TRUE, 0);
	gtk_box_pack_start(GTK_BOX(color_row), black, TRUE, TRUE, 0);
	gtk_toggle_button_set_active(
		GTK_TOGGLE_BUTTON(app.color_buttons[app.color]), TRUE);

	gtk_box_pack_start(GTK_BOX(root), make_section_label("Timer"),
			   FALSE, FALSE, 8);

	timer_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
	gtk_box_pack_start(GTK_BOX(root), timer_box, FALSE, FALSE, 0);

	manual = make_timer_button("Manual", TIMER_MANUAL, NULL);
	t5 = make_timer_button("5 min", TIMER_5, manual);
	t10 = make_timer_button("10 min", TIMER_10, manual);
	t30 = make_timer_button("30 min OLED Refresh", TIMER_30, manual);
	custom = make_timer_button("Custom", TIMER_CUSTOM, manual);
	gtk_box_pack_start(GTK_BOX(timer_box), manual, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(timer_box), t5, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(timer_box), t10, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(timer_box), t30, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(timer_box), custom, FALSE, FALSE, 0);
	gtk_toggle_button_set_active(
		GTK_TOGGLE_BUTTON(app.timer_buttons[app.timer]), TRUE);
	gtk_toggle_button_set_active(
		GTK_TOGGLE_BUTTON(app.color_buttons[app.color]), TRUE);

	build_custom_row(root);

	app.dock_check = gtk_check_button_new_with_label("Keep in dock");
	gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(app.dock_check),
				     app.keep_in_dock);
	gtk_widget_set_tooltip_text(app.dock_check,
		"Keep OLED Refresh in the dock. Right-click it for Start, Open, or Close");
	gtk_box_pack_start(GTK_BOX(root), app.dock_check, FALSE, FALSE, 2);
	g_signal_connect(app.dock_check, "toggled",
			 G_CALLBACK(on_dock_toggled), NULL);

	build_settings_row(root);

	start = gtk_button_new_with_label("Start");
	gtk_style_context_add_class(gtk_widget_get_style_context(start), "start");
	gtk_widget_set_halign(start, GTK_ALIGN_END);
	gtk_box_pack_end(GTK_BOX(root), start, FALSE, FALSE, 8);
	g_signal_connect(start, "clicked", G_CALLBACK(on_start), NULL);
}
