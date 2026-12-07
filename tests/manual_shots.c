/* The screenshots of the manual: not a test. It runs the real program (see ui_harness.h) in the
 * language given, with the sound of a synthetic watch and invented data, and saves PNG files.
 *
 *     tests/manual_shots en|es|de FOLDER
 *
 * Run it from the build folder, where make leaves the translations (po/locale). The pictures
 * are drawn by GTK, not taken from the screen: they have no title bar, and it does not matter
 * what is in front of the window. */
#include <glib/gstdio.h>

#include "ui_harness.h"

#define WINDOW_WIDTH 1760
#define WINDOW_HEIGHT 960
#define PIXELS 2 // of the picture, for each one of the window: sharp when printed

#define WATCH "Aurora 38"
#define LIFT_ANGLE 52.0
#define CAL -17 // 0.1 s/d

static const char *out_folder;

/* ---- The sound ---- */

/* What the program has to measure */
static struct {
	double rate, amp, be; // s/d, degrees, ms
} movement = {4.2, 292, 0.12};

static gint64 played; // frames

/* A number between -1 and 1, always the same for a beat and a use */
static double vary(gint64 beat, unsigned use)
{
	guint32 h = (guint32)beat * 2654435761u + use * 40503u;
	h = (h ^ (h >> 15)) * 2246822519u;
	h = (h ^ (h >> 13)) * 3266489917u;
	return (h ^ (h >> 16)) / 2147483648.0 - 1;
}

/* An impact t ms ago (or still to come): it rises fast, then the case rings */
static double impact(double t, double rise, double fall)
{
	if(t < 0) return exp(-t * t / (rise * rise));
	return 0.85 / (1 + t * t / (fall * fall)) + 0.15 * exp(-t / (4 * fall));
}

/* A beat at t ms from its last and strongest impact, the drop of the escape wheel. The
 * unlocking comes before it by the lift time, which gives the amplitude, and the impulse is
 * between both. */
static double beat_sound(gint64 beat, double t, double lift_ms)
{
	static const double khz[] = {3.3, 5.1, 7.4};
	const int toc = beat & 1;
	const double unlocking = (toc ? 0.17 : 0.13) * (1 + 0.15 * vary(beat, 1));
	const double impulse = (toc ? 0.50 : 0.56) * (1 + 0.15 * vary(beat, 2));
	const double drop = (toc ? 1.0 : 0.84) * (1 + 0.10 * vary(beat, 3));
	// The last two are rebounds
	const double parts[] = {unlocking * impact(t + lift_ms, 0.6, 0.8),
		impulse * impact(t + 0.57 * lift_ms, 0.7, 0.8), drop * impact(t, 0.7, 1.0),
		0.22 * impact(t - (toc ? 2.1 : 1.7), 0.4, 0.9),
		0.09 * impact(t - (toc ? 4.6 : 5.3), 0.5, 1.2)};
	double x = 0;
	for(unsigned p = 0; p < G_N_ELEMENTS(parts); p++)
		for(unsigned f = 0; f < G_N_ELEMENTS(khz); f++)
			x += parts[p] * sin(2 * M_PI * khz[f] * t + M_PI * vary(beat, 10 + 3 * p + f)) /
				G_N_ELEMENTS(khz);
	return x;
}

/* The sound that follows what was played before */
static float *movement_sound(long n, int channels, int rate)
{
	static GRand *noise;
	if(!noise) noise = g_rand_new_with_seed(38);
	float *x = g_new0(float, n *channels);
	for(long i = 0; i < n; i++)
		x[i * channels] = (float)g_rand_double_range(noise, -0.003, 0.003);
	// Two beats, in frames of a sound card whose error is CAL
	const double period = 7200.0 * rate * (1 + CAL / 864000.0) /
		(ui_watch.bph * (1 + movement.rate / 86400));
	const double ms = rate / 1000.0;
	const double before = 15 * ms, after = 50 * ms;
	for(gint64 b = MAX(0, (gint64)((played - after) / (period / 2)) - 1);; b++) {
		double at = b * period / 2 + (b & 1 ? movement.be * ms : 0) + 0.03 * ms * vary(b, 4);
		if(at - before > played + n) break;
		// The amplitude of a real movement is never still
		double seconds = at / rate;
		double amp = movement.amp + 2 * sin(seconds / 2.9) + 1.5 * sin(seconds / 7.3 + 1);
		// The program finds the end of the lift a little before the top of the last impact
		double lift_ms = period / ms / M_PI * asin(LIFT_ANGLE / 2 / amp) + 0.16;
		gint64 from = MAX(played, (gint64)(at - before));
		gint64 to = MIN(played + n, (gint64)(at + after));
		for(gint64 i = from; i < to; i++)
			x[(i - played) * channels] += (float)(0.5 * beat_sound(b, (i - at) / ms, lift_ms));
	}
	played += n;
	return x;
}

/* ---- The pictures ---- */

/* Save what the widget takes of its window, with a margin around it */
static void save(GtkWidget *widget, int margin, const char *name)
{
	GtkWidget *window = gtk_widget_get_toplevel(widget);
	int x = 0, y = 0, width = ui_width(widget), height = gtk_widget_get_allocated_height(widget);
	gtk_container_check_resize(GTK_CONTAINER(window));
	CHECK(gtk_widget_translate_coordinates(widget, window, 0, 0, &x, &y));
	int right = MIN(x + width + margin, gtk_widget_get_allocated_width(window));
	int bottom = MIN(y + height + margin, gtk_widget_get_allocated_height(window));
	x = MAX(x - margin, 0);
	y = MAX(y - margin, 0);
	cairo_surface_t *s = cairo_image_surface_create(
		CAIRO_FORMAT_RGB24, (right - x) * PIXELS, (bottom - y) * PIXELS);
	cairo_surface_set_device_scale(s, PIXELS, PIXELS);
	cairo_t *c = cairo_create(s);
	cairo_translate(c, -x, -y);
	gtk_widget_draw(window, c);
	CHECK(cairo_status(c) == CAIRO_STATUS_SUCCESS);
	cairo_destroy(c);
	char *file = g_strconcat(name, ".png", NULL);
	char *path = g_build_filename(out_folder, file, NULL);
	CHECK(cairo_surface_write_to_png(s, path) == CAIRO_STATUS_SUCCESS);
	printf("  %s\n", path);
	g_free(path);
	g_free(file);
	cairo_surface_destroy(s);
}

static int has_size(struct main_window *w)
{
	int width, height;
	gtk_window_get_size(GTK_WINDOW(w->window), &width, &height);
	if(width == WINDOW_WIDTH && height == WINDOW_HEIGHT) return 1;
	gtk_window_resize(GTK_WINDOW(w->window), WINDOW_WIDTH, WINDOW_HEIGHT);
	return 0;
}

/* The same size whatever the screen; the program starts maximized */
static void set_size(struct main_window *w)
{
	int least, natural;
	gtk_widget_get_preferred_width(w->window, &least, &natural);
	CHECK(least <= WINDOW_WIDTH); // the texts of a language may need more
	gtk_window_unmaximize(GTK_WINDOW(w->window));
	ui_wait(w, has_size);
}

/* ---- The scenes ---- */

static void sound_card(void)
{
	pa_fake.api_names[0] = "MME";
	pa_fake.api_names[1] = "Windows WASAPI";
	pa_fake.device_names[0] = "USB Microphone";
	pa_fake.device_names[1] = "Headphones";
	pa_fake.device_names[2] = "Webcam";
	pa_fake.device_names[3] = "USB Microphone";
	played = 0;
}

/* A watch lying dial up, measured for more than a minute */
static void measuring(struct main_window *w)
{
	set_size(w);
	set_watch(w, WATCH, ui_watch.bph, LIFT_ANGLE);
	watch_populate(w, NULL);
	CHECK(gtk_combo_box_set_active_id(GTK_COMBO_BOX(w->watch_combo_box), WATCH));
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(w->cal_spin_button), CAL);
	gtk_combo_box_set_active(GTK_COMBO_BOX(w->snapshot_position_combo), POS_DU);
	ui_signal(w);
	for(int i = 0; i < 75; i++) {
		ui_play(w, 1);
		ui_advance(w, 1);
	}
	save(w->window, 0, "main-window");
	save(gtk_widget_get_parent(w->active_panel->paperstrip_frame), 4, "paper-strip");
	save(gtk_widget_get_parent(w->active_panel->right_stack), 4, "waveform-panels");

	ui_menu(w, _("Audio settings…"));
	GtkWidget *dialog = ui_window(_("Audio settings"));
	CHECK(dialog);
	save(dialog, 0, "audio-settings");
	ui_close_window(dialog);
}

/* As main() of the program does, for a language that need not be the one of the system */
static void set_language(const char *language)
{
	char *lang = g_strdup_printf("%s.UTF-8",
		!strcmp(language, "es") ? "es_ES" : !strcmp(language, "de") ? "de_DE" : "en_US");
	g_setenv("LANGUAGE", language, TRUE);
	g_setenv("LANG", lang, TRUE);
	g_unsetenv("LC_ALL");
	g_unsetenv("LC_MESSAGES");
	setlocale(LC_MESSAGES, "");
	bindtextdomain(PACKAGE, "po/locale");
	bind_textdomain_codeset(PACKAGE, "UTF-8");
	textdomain(PACKAGE);
	// Not English by mistake, without the translations
	CHECK(!strcmp(language, "en") == !strcmp(_("Quit"), "Quit"));
	g_free(lang);
}

int main(int argc, char **argv)
{
	if(argc != 3 || (strcmp(argv[1], "en") && strcmp(argv[1], "es") && strcmp(argv[1], "de"))) {
		fprintf(stderr, "usage: %s en|es|de FOLDER\n", argv[0]);
		return 2;
	}
	out_folder = argv[2];
	CHECK(!g_mkdir_with_parents(out_folder, 0755));
	ui_init();
	set_language(argv[1]);
	ui_watch.bph = 28800;
	ui_watch.sound = movement_sound;
	ui_before_start = sound_card;
	ui_run("measuring", measuring);
	ui_finish();
	return 0;
}
