/* SPDX-License-Identifier: MIT */
/*
 * OLED Refresh
 *
 * Shared types, constants, and helpers for the launcher, session,
 * and desktop integration code.
 */

#ifndef OLED_REFRESH_H
#define OLED_REFRESH_H

#include <gtk/gtk.h>

#define APP_ID			"io.oledrefresh.OledRefresh"
#define DESKTOP_ID		"io.oledrefresh.OledRefresh.desktop"
#define EXTENSION_UUID		"oledrefresh@io.oledrefresh"
#define CONFIG_NAME		"oled-refresh.conf"
#define STYLE_NAME		"oled-refresh.css"

#define CUSTOM_MIN_MINUTES	30
#define CUSTOM_MAX_MINUTES	360
#define CUSTOM_STEP_MINUTES	15
#define TIMER_FONT_PX		42
#define BOUNCE_SPEED		55.0
#define FRAME_MS		16

#ifndef DATADIR
#define DATADIR			"/usr/share"
#endif

enum color_id {
	COLOR_RED = 0,
	COLOR_GREEN,
	COLOR_BLUE,
	COLOR_BLACK,
	COLOR_COUNT
};

enum timer_id {
	TIMER_MANUAL = 0,
	TIMER_5,
	TIMER_10,
	TIMER_30,
	TIMER_CUSTOM,
	TIMER_COUNT
};

/*
 * Process-wide application state. GTK owns the widgets; this struct
 * keeps the live session, saved preferences, and animation data.
 */
struct oled_app {
	GtkApplication *app;
	GtkWidget *launcher;
	GtkWidget *color_buttons[COLOR_COUNT];
	GtkWidget *timer_buttons[TIMER_COUNT];
	GtkWidget *custom_box;
	GtkWidget *hour_entry;
	GtkWidget *min_entry;
	GtkWidget *custom_minus;
	GtkWidget *custom_plus;
	GtkWidget *dock_check;
	GtkWidget *settings_check;
	GtkWidget *settings_info;
	GtkWidget *settings_hint;

	GtkWidget *session;
	GtkWidget *canvas;
	guint inhibit_cookie;
	guint screensaver_cookie;
	gboolean screensaver_held;
	guint frame_source;
	guint clock_source;

	enum color_id color;
	enum timer_id timer;
	int custom_minutes;
	gboolean keep_in_dock;
	gboolean keep_in_settings;
	gboolean start_hidden;
	gboolean started_from_settings;
	gboolean exit_after_session;
	gboolean app_held;
	gboolean ui_ready;

	int remaining_sec;
	gint64 session_end_us;

	double timer_x;
	double timer_y;
	double timer_w;
	double timer_h;
	double vel_x;
	double vel_y;
	gint64 last_frame_us;
	gboolean timer_placed;
};

extern struct oled_app app;

/* Command-line flags parsed before GtkApplication activate. */
extern gboolean opt_start_hidden;
extern gboolean opt_start_now;
extern gboolean opt_open_now;
extern gboolean opt_close_now;
extern gboolean opt_from_settings;
extern gboolean opt_preset;

int clamp_custom_minutes(int minutes);
void load_settings(void);
void save_settings(void);
void apply_background_mode(void);
gboolean keeps_running(void);

void start_session(void);
void end_session(void);
void start_saved_session(void);
void start_preset_session(void);

void apply_css(void);
void build_launcher(GtkApplication *gtk_app);
void present_launcher(void);
void update_custom_controls(void);
void apply_custom_entry(void);
void update_settings_hint(void);

#endif /* OLED_REFRESH_H */
