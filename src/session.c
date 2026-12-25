// SPDX-License-Identifier: MIT
/*
 * Fullscreen color session and bouncing countdown.
 *
 * The timer moves so a static clock cannot wear a single patch of an
 * OLED panel during a long refresh.
 */

#include "oled-refresh.h"

#include <gio/gio.h>
#include <stdio.h>

static const GdkRGBA colors[] = {
	{ 1.0, 0.0, 0.0, 1.0 },
	{ 0.0, 1.0, 0.0, 1.0 },
	{ 0.0, 0.0, 1.0, 1.0 },
	{ 0.0, 0.0, 0.0, 1.0 },
};

static void
format_countdown(char *buf, size_t n, int remaining)
{
	int hours;
	int mins;
	int secs;

	if (remaining < 0)
		remaining = 0;

	hours = remaining / 3600;
	mins = (remaining % 3600) / 60;
	secs = remaining % 60;

	if (hours > 0)
		snprintf(buf, n, "%d:%02d:%02d", hours, mins, secs);
	else
		snprintf(buf, n, "%02d:%02d", mins, secs);
}

static int
selected_duration_sec(void)
{
	switch (app.timer) {
	case TIMER_5:
		return 5 * 60;
	case TIMER_10:
		return 10 * 60;
	case TIMER_30:
		return 30 * 60;
	case TIMER_CUSTOM:
		return app.custom_minutes * 60;
	case TIMER_MANUAL:
	default:
		return 0;
	}
}

static void
timer_rgba(GdkRGBA *out)
{
	switch (app.color) {
	case COLOR_RED:
		out->red = 0.45;
		out->green = 0.0;
		out->blue = 0.0;
		break;
	case COLOR_GREEN:
		out->red = 0.0;
		out->green = 0.35;
		out->blue = 0.0;
		break;
	case COLOR_BLUE:
		out->red = 0.55;
		out->green = 0.55;
		out->blue = 0.85;
		break;
	case COLOR_BLACK:
	default:
		out->red = 0.28;
		out->green = 0.28;
		out->blue = 0.28;
		break;
	}
	out->alpha = 1.0;
}

static void
measure_timer(cairo_t *cr, const char *text)
{
	cairo_text_extents_t ext;

	cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL,
			       CAIRO_FONT_WEIGHT_NORMAL);
	cairo_set_font_size(cr, TIMER_FONT_PX);
	cairo_text_extents(cr, text, &ext);
	app.timer_w = ext.width + 8.0;
	app.timer_h = ext.height + 8.0;
}

static void
place_timer_if_needed(int width, int height)
{
	if (app.timer_placed)
		return;
	if (width <= 0 || height <= 0)
		return;

	app.timer_x = (width - app.timer_w) * 0.35;
	app.timer_y = (height - app.timer_h) * 0.40;
	app.vel_x = BOUNCE_SPEED;
	app.vel_y = BOUNCE_SPEED * 0.73;
	app.timer_placed = TRUE;
}

static void
bounce_timer(int width, int height, double dt)
{
	double max_x;
	double max_y;

	if (width <= 0 || height <= 0)
		return;

	max_x = width - app.timer_w;
	max_y = height - app.timer_h;
	if (max_x < 0)
		max_x = 0;
	if (max_y < 0)
		max_y = 0;

	app.timer_x += app.vel_x * dt;
	app.timer_y += app.vel_y * dt;

	if (app.timer_x <= 0) {
		app.timer_x = 0;
		app.vel_x = BOUNCE_SPEED;
	} else if (app.timer_x >= max_x) {
		app.timer_x = max_x;
		app.vel_x = -BOUNCE_SPEED;
	}

	if (app.timer_y <= 0) {
		app.timer_y = 0;
		app.vel_y = BOUNCE_SPEED * 0.73;
	} else if (app.timer_y >= max_y) {
		app.timer_y = max_y;
		app.vel_y = -BOUNCE_SPEED * 0.73;
	}
}

static GDBusConnection *
session_bus(void)
{
	if (!app.app)
		return NULL;
	return g_application_get_dbus_connection(G_APPLICATION(app.app));
}

/*
 * Ask the desktop screensaver to stay off for this session. GTK already
 * inhibits idle through gnome-session; this is a second idle lock so a
 * timed refresh still outlasts Ubuntu's blank and dim timers.
 */
static void
inhibit_screensaver(void)
{
	GDBusConnection *bus;
	GVariant *ret;
	GError *error = NULL;

	if (app.screensaver_held)
		return;

	bus = session_bus();
	if (!bus)
		return;

	ret = g_dbus_connection_call_sync(
		bus,
		"org.freedesktop.ScreenSaver",
		"/org/freedesktop/ScreenSaver",
		"org.freedesktop.ScreenSaver",
		"Inhibit",
		g_variant_new("(ss)", "OLED Refresh",
			      "OLED refresh session in progress"),
		G_VARIANT_TYPE("(u)"),
		G_DBUS_CALL_FLAGS_NONE,
		-1,
		NULL,
		&error);
	if (!ret) {
		g_clear_error(&error);
		return;
	}

	g_variant_get(ret, "(u)", &app.screensaver_cookie);
	g_variant_unref(ret);
	app.screensaver_held = TRUE;
}

static void
uninhibit_screensaver(void)
{
	GDBusConnection *bus;
	GError *error = NULL;

	if (!app.screensaver_held)
		return;

	bus = session_bus();
	if (bus) {
		g_dbus_connection_call_sync(
			bus,
			"org.freedesktop.ScreenSaver",
			"/org/freedesktop/ScreenSaver",
			"org.freedesktop.ScreenSaver",
			"UnInhibit",
			g_variant_new("(u)", app.screensaver_cookie),
			NULL,
			G_DBUS_CALL_FLAGS_NONE,
			-1,
			NULL,
			&error);
		g_clear_error(&error);
	}

	app.screensaver_cookie = 0;
	app.screensaver_held = FALSE;
}

/*
 * Keep the screen on and the laptop awake only while a session is
 * running. Ubuntu dim, blank, and suspend timers resume as soon as the
 * session ends.
 */
static void
keep_session_awake(GtkWindow *window)
{
	if (!app.app || app.inhibit_cookie)
		return;

	app.inhibit_cookie = gtk_application_inhibit(
		app.app,
		window,
		GTK_APPLICATION_INHIBIT_IDLE | GTK_APPLICATION_INHIBIT_SUSPEND,
		"OLED refresh session in progress");
	inhibit_screensaver();
}

static void
release_session_awake(void)
{
	if (app.inhibit_cookie) {
		gtk_application_uninhibit(app.app, app.inhibit_cookie);
		app.inhibit_cookie = 0;
	}
	uninhibit_screensaver();
}

void
end_session(void)
{
	if (app.frame_source) {
		g_source_remove(app.frame_source);
		app.frame_source = 0;
	}
	if (app.clock_source) {
		g_source_remove(app.clock_source);
		app.clock_source = 0;
	}
	release_session_awake();
	if (app.session) {
		gtk_widget_destroy(app.session);
		app.session = NULL;
		app.canvas = NULL;
	}

	/*
	 * A session started from the Quick Settings tile should vanish
	 * without bringing the launcher back.
	 */
	if (app.started_from_settings) {
		app.started_from_settings = FALSE;
		if (app.launcher)
			gtk_widget_hide(app.launcher);
		if (app.exit_after_session || (!keeps_running() && app.app)) {
			app.exit_after_session = FALSE;
			if (app.app)
				g_application_quit(G_APPLICATION(app.app));
		}
		return;
	}

	present_launcher();
}

static gboolean
on_session_draw(GtkWidget *widget, cairo_t *cr, gpointer data)
{
	int width = gtk_widget_get_allocated_width(widget);
	int height = gtk_widget_get_allocated_height(widget);
	const GdkRGBA *bg = &colors[app.color];
	char text[16];
	GdkRGBA fg;
	cairo_text_extents_t ext;

	(void)data;

	cairo_set_source_rgb(cr, bg->red, bg->green, bg->blue);
	cairo_paint(cr);

	if (app.timer == TIMER_MANUAL)
		return FALSE;

	format_countdown(text, sizeof(text), app.remaining_sec);
	measure_timer(cr, text);
	place_timer_if_needed(width, height);

	timer_rgba(&fg);
	cairo_set_source_rgb(cr, fg.red, fg.green, fg.blue);
	cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL,
			       CAIRO_FONT_WEIGHT_NORMAL);
	cairo_set_font_size(cr, TIMER_FONT_PX);
	cairo_text_extents(cr, text, &ext);
	cairo_move_to(cr, app.timer_x - ext.x_bearing + 4.0,
		      app.timer_y - ext.y_bearing + 4.0);
	cairo_show_text(cr, text);

	return FALSE;
}

static gboolean
on_frame(gpointer data)
{
	gint64 now;
	double dt;
	int width;
	int height;

	(void)data;

	if (!app.canvas)
		return G_SOURCE_REMOVE;

	now = g_get_monotonic_time();
	dt = (now - app.last_frame_us) / 1000000.0;
	app.last_frame_us = now;
	if (dt <= 0.0 || dt > 0.1)
		dt = FRAME_MS / 1000.0;

	width = gtk_widget_get_allocated_width(app.canvas);
	height = gtk_widget_get_allocated_height(app.canvas);

	if (app.timer != TIMER_MANUAL) {
		char text[16];
		cairo_surface_t *surface;
		cairo_t *cr;

		surface = cairo_image_surface_create(CAIRO_FORMAT_A8, 1, 1);
		cr = cairo_create(surface);

		format_countdown(text, sizeof(text), app.remaining_sec);
		measure_timer(cr, text);
		cairo_destroy(cr);
		cairo_surface_destroy(surface);

		place_timer_if_needed(width, height);
		bounce_timer(width, height, dt);
	}

	gtk_widget_queue_draw(app.canvas);
	return G_SOURCE_CONTINUE;
}

static gboolean
on_clock(gpointer data)
{
	gint64 now;
	int remaining;

	(void)data;

	if (!app.session)
		return G_SOURCE_REMOVE;

	now = g_get_monotonic_time();
	remaining = (int)((app.session_end_us - now + 999999) / 1000000);
	if (remaining < 0)
		remaining = 0;
	app.remaining_sec = remaining;

	if (app.canvas)
		gtk_widget_queue_draw(app.canvas);

	if (remaining <= 0) {
		end_session();
		return G_SOURCE_REMOVE;
	}
	return G_SOURCE_CONTINUE;
}

static gboolean
on_session_key(GtkWidget *widget, GdkEventKey *event, gpointer data)
{
	(void)widget;
	(void)event;
	(void)data;
	end_session();
	return TRUE;
}

static gboolean
on_session_click(GtkWidget *widget, GdkEventButton *event, gpointer data)
{
	(void)widget;
	(void)event;
	(void)data;
	end_session();
	return TRUE;
}

static gboolean
on_session_delete(GtkWidget *widget, GdkEvent *event, gpointer data)
{
	(void)widget;
	(void)event;
	(void)data;
	end_session();
	return TRUE;
}

static void
hide_cursor(GtkWidget *window)
{
	GdkWindow *gdk_window = gtk_widget_get_window(window);
	GdkDisplay *display;
	GdkCursor *cursor;

	if (!gdk_window)
		return;

	display = gdk_window_get_display(gdk_window);
	cursor = gdk_cursor_new_for_display(display, GDK_BLANK_CURSOR);
	gdk_window_set_cursor(gdk_window, cursor);
	g_object_unref(cursor);
}

static void
on_session_realize(GtkWidget *widget, gpointer data)
{
	(void)data;
	hide_cursor(widget);
}

void
start_session(void)
{
	GtkWidget *window;
	GtkWidget *canvas;
	int duration;

	apply_custom_entry();
	gtk_widget_hide(app.launcher);

	window = gtk_application_window_new(app.app);
	gtk_window_set_title(GTK_WINDOW(window), "OLED Refresh");
	gtk_window_set_decorated(GTK_WINDOW(window), FALSE);
	gtk_window_fullscreen(GTK_WINDOW(window));
	gtk_widget_add_events(window, GDK_BUTTON_PRESS_MASK | GDK_KEY_PRESS_MASK);

	canvas = gtk_drawing_area_new();
	gtk_widget_set_hexpand(canvas, TRUE);
	gtk_widget_set_vexpand(canvas, TRUE);
	gtk_container_add(GTK_CONTAINER(window), canvas);

	app.session = window;
	app.canvas = canvas;
	app.timer_placed = FALSE;
	app.last_frame_us = g_get_monotonic_time();

	duration = selected_duration_sec();
	app.remaining_sec = duration;
	if (duration > 0) {
		app.session_end_us = g_get_monotonic_time() +
				     (gint64)duration * 1000000;
		app.clock_source = g_timeout_add(200, on_clock, NULL);
		app.frame_source = g_timeout_add(FRAME_MS, on_frame, NULL);
	}

	gtk_widget_add_events(canvas, GDK_BUTTON_PRESS_MASK | GDK_KEY_PRESS_MASK);
	gtk_widget_set_can_focus(window, TRUE);
	gtk_widget_set_can_focus(canvas, TRUE);

	g_signal_connect(canvas, "draw", G_CALLBACK(on_session_draw), NULL);
	g_signal_connect(canvas, "button-press-event",
			 G_CALLBACK(on_session_click), NULL);
	g_signal_connect(canvas, "key-press-event",
			 G_CALLBACK(on_session_key), NULL);
	g_signal_connect(window, "key-press-event",
			 G_CALLBACK(on_session_key), NULL);
	g_signal_connect(window, "button-press-event",
			 G_CALLBACK(on_session_click), NULL);
	g_signal_connect(window, "delete-event",
			 G_CALLBACK(on_session_delete), NULL);
	g_signal_connect(window, "realize",
			 G_CALLBACK(on_session_realize), NULL);

	gtk_widget_show_all(window);
	gtk_window_present(GTK_WINDOW(window));
	gtk_widget_grab_focus(window);
	keep_session_awake(GTK_WINDOW(window));
}

void
start_saved_session(void)
{
	if (app.session)
		return;
	app.started_from_settings = TRUE;
	start_session();
}

/*
 * Start the saved color and timer. Keyboard macros call this through
 * oled-refresh --preset.
 */
void
start_preset_session(void)
{
	start_saved_session();
}
