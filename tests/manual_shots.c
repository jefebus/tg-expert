/* The screenshots of the manual: not a test. It runs the real program (see ui_harness.h) in the
 * language given, with the sound of a synthetic watch and invented data, and saves PNG files.
 *
 *     tests/manual_shots en|es|de|common FOLDER [SCENE]
 *
 * "common" is for the pictures without text, the same in every language. The report is saved
 * as the PDF that the program writes.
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

/* The invented data that depends on the language */
static const struct texts {
	const char *language, *locale;
	const char *microphone, *headphones, *webcam;
	const char *project, *owner, *notes;
	const char *run_names[2];
	const char *snapshot_notes;
	const char *mark; // text of a mark of an event on the Trend
	// Settings > Report letterhead: an invented workshop
	const char *company, *watchmaker, *address, *phone, *email, *tax_id;
} all_texts[] = {
	{"en", "en_US.UTF-8", "USB Microphone", "Headphones", "Webcam", "Aurora 38, regulation", "A. Example",
		"### Before and after regulating\n\n"
		"Fully wound, and measured after one hour.\n\n"
		"- Run 1: as received.\n"
		"- Run 2: after regulating the rate and the beat error.",
		{"As received", "Regulated"},
		"Regulated from +14 to +4 s/d. Good amplitude and low beat error.\n\n"
		"Measure it again in 24 hours.",
		"microphone moved",
		"Example Watch Workshop", "A. Watchmaker", "12 Clock Lane\nLondon EC1A 1AA",
		"+44 20 0000 0000", "workshop@example.com", "GB 000 0000 00"},
	{"es", "es_ES.UTF-8", "Micrófono USB", "Auriculares", "Cámara web", "Aurora 38, ajuste", "A. Ejemplo",
		"### Antes y después del ajuste\n\n"
		"Con toda la cuerda, y medido al cabo de una hora.\n\n"
		"- Tramo 1: como llegó.\n"
		"- Tramo 2: tras ajustar la marcha y el error de batido.",
		{"Como llegó", "Ajustado"},
		"Ajustado de +14 a +4 s/d. Buena amplitud y poco error de batido.\n\n"
		"Volver a medirlo dentro de 24 horas.",
		"micrófono movido",
		"Relojería Ejemplo", "A. Relojero", "Calle del Reloj 12\n28013 Madrid",
		"+34 910 000 000", "taller@example.com", "B00000000"},
	{"de", "de_DE.UTF-8", "USB-Mikrofon", "Kopfhörer", "Webcam", "Aurora 38, Regulierung", "A. Beispiel",
		"### Vor und nach der Regulierung\n\n"
		"Voll aufgezogen und nach einer Stunde gemessen.\n\n"
		"- Abschnitt 1: wie erhalten.\n"
		"- Abschnitt 2: nach der Regulierung von Gang und Abfallfehler.",
		{"Wie erhalten", "Reguliert"},
		"Von +14 auf +4 s/d reguliert. Gute Amplitude und geringer Abfallfehler.\n\n"
		"In 24 Stunden erneut messen.",
		"Mikrofon verschoben",
		"Uhrenwerkstatt Beispiel", "A. Uhrmacher", "Uhrmacherweg 12\n10115 Berlin",
		"+49 30 0000000", "werkstatt@example.com", "DE000000000"},
};
static const struct texts *texts = all_texts;

/* ---- The sound ---- */

/* What the program has to measure */
struct movement {
	double rate, amp, be;	    // s/d, degrees, ms
	double irregularity, noise; // ms from a beat to another; of the full scale
};
#define STEADY 0.03, 0.003

static const struct movement regulated[POS_COUNT] = {
	[POS_DU] = {4.2, 292, 0.12, STEADY},
	[POS_DD] = {5.0, 288, 0.15, STEADY},
	[POS_CU] = {1.8, 266, 0.22, STEADY},
	[POS_CD] = {-0.6, 262, 0.28, STEADY},
	[POS_CL] = {2.4, 264, 0.19, STEADY},
};
static const struct movement received[POS_COUNT] = {
	[POS_DU] = {14.2, 271, 0.62, STEADY},
	[POS_CD] = {7.9, 241, 0.74, STEADY},
};
static struct movement movement;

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
		x[i * channels] = (float)g_rand_double_range(noise, -movement.noise, movement.noise);
	if(movement.amp <= 0) { // no watch
		played += n;
		return x;
	}
	// Two beats, in frames of a sound card whose error is CAL
	const double period = 7200.0 * rate * (1 + CAL / 864000.0) /
		(ui_watch.bph * (1 + movement.rate / 86400));
	const double ms = rate / 1000.0;
	const double before = 15 * ms, after = 50 * ms;
	for(gint64 b = MAX(0, (gint64)((played - after) / (period / 2)) - 1);; b++) {
		double at = b * period / 2 + (b & 1 ? movement.be * ms : 0) +
			movement.irregularity * ms * vary(b, 4);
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

/* The tick of a quartz watch, once a second, for the calibration */
static float *quartz_sound(long n, int channels, int rate)
{
	float *x = movement_sound(n, channels, rate); // without beats: only the noise
	const double second = rate * (1 + CAL / 864000.0), ms = rate / 1000.0;
	gint64 start = played - n;
	for(gint64 tick = (gint64)(start / second);; tick++) {
		double at = tick * second + 200 * ms;
		if(at > played) break;
		for(gint64 i = MAX(start, (gint64)ceil(at)); i < MIN(played, (gint64)(at + 30 * ms)); i++) {
			double t = (i - at) / ms;
			x[(i - start) * channels] += (float)(0.5 * exp(-t / 1.5) * sin(2 * M_PI * 4 * t));
		}
	}
	return x;
}

/* ---- The pictures ---- */

/* If set, a scrolled window drawn whole, without scrolling: the window cannot be taller than the
 * screen */
static GtkWidget *unscrolled;

/* Resize a window and wait until it has that size */
static void resize(GtkWidget *window, int width, int height)
{
	if(gtk_widget_get_width(window) == width && gtk_widget_get_height(window) == height) return;
	// GTK 4 gives a window shown the size it has: it takes the new one when shown again
	gtk_widget_set_visible(window, FALSE);
	gtk_window_unmaximize(GTK_WINDOW(window));
	gtk_window_set_default_size(GTK_WINDOW(window), width, height);
	gtk_window_present(GTK_WINDOW(window));
	for(int i = 0; i < 6000 && (gtk_widget_get_width(window) != width || gtk_widget_get_height(window) != height);
		i++) {
		g_usleep(10000);
		ui_settle();
	}
	CHECK(gtk_widget_get_width(window) == width && gtk_widget_get_height(window) == height);
}

/* Where a widget is in its window, as a rectangle */
static graphene_rect_t place(GtkWidget *widget, GtkWidget *window)
{
	graphene_rect_t r;
	CHECK(gtk_widget_compute_bounds(widget, window, &r));
	return r;
}

/* Draw the window, or a band of it (y from top to bottom) moved down by dy */
static void draw_band(GtkSnapshot *s, GdkPaintable *window, int width, int height, double top,
	double bottom, double dy)
{
	gtk_snapshot_save(s);
	gtk_snapshot_push_clip(s, &GRAPHENE_RECT_INIT(0, top + dy, width, bottom - top));
	gtk_snapshot_translate(s, &GRAPHENE_POINT_INIT(0, dy));
	gdk_paintable_snapshot(window, s, width, height);
	gtk_snapshot_pop(s);
	gtk_snapshot_restore(s);
}

/* Save what the widget takes of its window, with a margin around it, or less of its right and
 * of its bottom if the size (0 for all) is smaller. Of a window, its contents with their margin:
 * without the title bar that GTK may draw itself. */
static void save_part(GtkWidget *widget, int margin, int part_width, int part_height, const char *name)
{
	GtkWidget *window = GTK_WIDGET(gtk_widget_get_root(widget));
	// As the window in use, also if it is not: the person may be using another
	gtk_window_set_mnemonics_visible(GTK_WINDOW(window), FALSE);
	gtk_widget_unset_state_flags(window, GTK_STATE_FLAG_BACKDROP);
	// What has changed is shown after some frames
	for(int i = 0; i < 20; i++) {
		g_usleep(10000);
		ui_settle();
	}
	ui_width(widget);
	int window_width = gtk_widget_get_width(window), window_height = gtk_widget_get_height(window);
	/* A window just shown (after a file chooser, say) may draw nothing yet: wait until
	 * it does, up to a few seconds */
	for(int i = 0; i < 200; i++) {
		GdkPaintable *probe = gtk_widget_paintable_new(window);
		GtkSnapshot *s = gtk_snapshot_new();
		gdk_paintable_snapshot(probe, s, window_width, window_height);
		GskRenderNode *n = gtk_snapshot_free_to_node(s);
		g_object_unref(probe);
		if(n) {
			gsk_render_node_unref(n);
			break;
		}
		g_usleep(20000);
		ui_settle();
		window_width = gtk_widget_get_width(window);
		window_height = gtk_widget_get_height(window);
	}

	graphene_rect_t r;
	if(GTK_IS_WINDOW(widget)) {
		GtkWidget *contents = gtk_window_get_child(GTK_WINDOW(widget));
		r = place(contents, window);
		graphene_rect_inset(&r, -gtk_widget_get_margin_start(contents), -gtk_widget_get_margin_top(contents));
	} else
		r = place(widget, window);

	/* The scrolled window drawn whole: the window above it, its contents, and the window below
	 * it lower by what they add */
	GdkPaintable *paintable = gtk_widget_paintable_new(window);
	GtkSnapshot *snapshot = gtk_snapshot_new();
	gtk_snapshot_scale(snapshot, PIXELS, PIXELS);
	double extra = 0;
	if(unscrolled) {
		GtkWidget *inner = gtk_widget_get_first_child(gtk_scrolled_window_get_child(GTK_SCROLLED_WINDOW(unscrolled)));
		graphene_rect_t box = place(unscrolled, window);
		extra = MAX(0, gtk_widget_get_height(inner) - box.size.height);
		GdkRGBA background = {0.98, 0.98, 0.98, 1};
		G_GNUC_BEGIN_IGNORE_DEPRECATIONS
		gtk_style_context_lookup_color(gtk_widget_get_style_context(window), "theme_bg_color", &background);
		G_GNUC_END_IGNORE_DEPRECATIONS
		gtk_snapshot_append_color(snapshot, &background,
			&GRAPHENE_RECT_INIT(0, 0, window_width, window_height + extra));
		double bottom = box.origin.y + box.size.height;
		draw_band(snapshot, paintable, window_width, window_height, 0, box.origin.y, 0);
		draw_band(snapshot, paintable, window_width, window_height, bottom, window_height, extra);
		GdkPaintable *whole = gtk_widget_paintable_new(inner);
		gtk_snapshot_save(snapshot);
		gtk_snapshot_translate(snapshot, &box.origin);
		gdk_paintable_snapshot(whole, snapshot, box.size.width, gtk_widget_get_height(inner));
		gtk_snapshot_restore(snapshot);
		g_object_unref(whole);
		r.size.height += extra;
	} else
		gdk_paintable_snapshot(paintable, snapshot, window_width, window_height);
	GskRenderNode *node = gtk_snapshot_free_to_node(snapshot);
	CHECK(node);

	int x = (int)r.origin.x, y = (int)r.origin.y;
	int width = (int)r.size.width, height = (int)r.size.height;
	if(part_width) width = MIN(width, part_width);
	if(part_height) height = MIN(height, part_height);
	int right = MIN(x + width + margin, window_width);
	int bottom = MIN(y + height + margin, window_height + (int)extra);
	x = MAX(x - margin, 0);
	y = MAX(y - margin, 0);
	GskRenderer *renderer = gtk_native_get_renderer(GTK_NATIVE(window));
	GdkTexture *texture = gsk_renderer_render_texture(renderer, node,
		&GRAPHENE_RECT_INIT(x * PIXELS, y * PIXELS, (right - x) * PIXELS, (bottom - y) * PIXELS));
	gsk_render_node_unref(node);
	g_object_unref(paintable);
	CHECK(texture);
	char *file = g_strconcat(name, ".png", NULL);
	char *path = g_build_filename(out_folder, file, NULL);
	CHECK(gdk_texture_save_to_png(texture, path));
	printf("  %s\n", path);
	g_free(path);
	g_free(file);
	g_object_unref(texture);
}

static void save(GtkWidget *widget, int margin, const char *name)
{
	save_part(widget, margin, 0, 0, name);
}

/* The same size whatever the screen; the program starts maximized */
static void set_size(struct main_window *w)
{
	int least = 0, natural = 0;
	gtk_widget_measure(w->window, GTK_ORIENTATION_HORIZONTAL, -1, &least, &natural, NULL, NULL);
	CHECK(least <= WINDOW_WIDTH); // the texts of a language may need more
	g_object_set(gtk_settings_get_default(), "gtk-enable-animations", FALSE, NULL);
	resize(w->window, WINDOW_WIDTH, WINDOW_HEIGHT);
}

/* ---- The scenes ---- */

static void sound_card(void)
{
	pa_fake.api_names[0] = "MME";
	pa_fake.api_names[1] = "Windows WASAPI";
	pa_fake.device_names[0] = texts->microphone;
	pa_fake.device_names[1] = texts->headphones;
	pa_fake.device_names[2] = texts->webcam;
	pa_fake.device_names[3] = texts->microphone;
	played = 0;
	movement = regulated[POS_DU];
	ui_watch = (struct ui_watch){28800, movement_sound};
}

static void set_position(struct main_window *w, int position)
{
	gtk_combo_box_set_active(GTK_COMBO_BOX(w->snapshot_position_combo), position);
}

static void show_page(struct output_panel *op, const char *name)
{
	gtk_stack_set_visible_child_full(GTK_STACK(op->right_stack), name, GTK_STACK_TRANSITION_TYPE_NONE);
	ui_settle();
}

static GtkWidget *right_side(struct output_panel *op)
{
	return gtk_widget_get_parent(op->right_stack);
}

/* The window, with the watch chosen */
static void set_up(struct main_window *w)
{
	set_size(w);
	set_watch(w, WATCH, ui_watch.bph, LIFT_ANGLE);
	watch_populate(w, NULL);
	CHECK(gtk_combo_box_set_active_id(GTK_COMBO_BOX(w->watch_combo_box), WATCH));
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(w->cal_spin_button), CAL);
}

static void play(struct main_window *w, int seconds)
{
	for(int i = 0; i < seconds; i++) {
		ui_play(w, 1);
		ui_advance(w, 1);
	}
}

/* Go on until the program shows what it has to: each result varies a little */
static void play_until_close(struct main_window *w)
{
	const struct snapshot *s = w->active_snapshot;
	for(int i = 0; i < 60 && (fabs(s->amp - movement.amp) > 3 || fabs(s->be - movement.be) > 0.04); i++) {
		play(w, 1);
		s = w->active_snapshot;
	}
	printf("  measured: %.1f s/d, %.0f deg, %.2f ms\n", s->rate, s->amp, s->be);
}

/* Several of vary() together: most are small */
static double scatter(gint64 k, unsigned use)
{
	return (vary(k, use) + vary(k, use + 1) + vary(k, use + 2)) / 1.7;
}

/* Readings of the Trend for some time, from a time after the watch was turned, as those of a
 * real watch: it settles, and then they wander a little. The sound would take as long as the
 * measurement. */
static void readings(struct main_window *w, const struct movement *m, int from, int seconds)
{
	static gint64 k; // of all the readings
	for(int s = from; s < from + seconds; s += TREND_INTERVAL_S, k++) {
		audio_clock_advance((uint64_t)TREND_INTERVAL_S * 1000);
		double settling = exp(-s / 7.0);
		double wander = sin(2 * M_PI * s / 150) + 0.6 * sin(2 * M_PI * s / 60);
		double amp_change = 2.5 * wander + 2.5 * scatter(k, 20);
		double amp = m->amp + amp_change - 14 * settling;
		double rate = m->rate + 0.06 * amp_change + 0.4 * scatter(k, 30) + 7 * settling;
		double be = fabs(m->be + 0.04 * scatter(k, 40) + 0.1 * settling);
		double difference = 1.5 + vary(k, 50); // of the tic from the mean

		CHECK(w->active_snapshot->pb);
		struct snapshot *r = snapshot_clone(w->active_snapshot);
		struct processing_buffers *p = r->pb;
		// What compute_results() turns into these values
		double sample_rate = r->nominal_sr * (1 + (double)w->cal / (10 * 3600 * 24));
		p->period = 7200 * sample_rate / (ui_watch.bph * (1 + rate / (24 * 3600)));
		p->amp = amp / w->la;
		p->be = be * sample_rate / 1000;
		p->tic_fall_offset = p->toc_fall_offset = 0;
		p->tic_pulse = p->period / M_PI * asin(w->la / 2 / (amp + difference));
		p->toc_pulse = p->period / M_PI * asin(w->la / 2 / (amp - difference));
		r->is_old = r->rate_only = 0;
		r->reading_us = audio_clock_us();
		lock_computer(w->computer);
		g_queue_push_tail(&w->computer->readings, r);
		unlock_computer(w->computer);
		refresh(w);
	}
	ui_settle();
}

/* The column "now" of the Trend takes the tic and the toc from the sound, which is another */
static void show_last_reading(struct output_panel *op)
{
	const struct trend_sample *last = &op->trend->samples[op->trend->count - 1];
	op->snst->tic_amp = last->tic_amp;
	op->snst->toc_amp = last->toc_amp;
}

/* A watch lying dial up, measured for more than a minute */
static void measuring(struct main_window *w)
{
	set_up(w);
	set_position(w, POS_DU);
	ui_signal(w);
	play(w, 75);
	play_until_close(w);
	save(w->window, 0, "main-window");
	save(gtk_widget_get_parent(w->active_panel->paperstrip_frame), 4, "paper-strip");
	save(right_side(w->active_panel), 4, "waveform-panels");

	ui_menu(w, _("Audio settings…"));
	GtkWidget *dialog = ui_window(_("Audio settings"));
	CHECK(dialog);
	save(dialog, 0, "audio-settings");
	ui_close_window(dialog);

	ui_menu(w, _("Algorithm configuration…"));
	play(w, 2);
	save(right_side(w->active_panel), 4, "algorithm-diagnostic");
	gtk_window_destroy(GTK_WINDOW(w->algorithm_dialog));
	ui_settle();
}

/* The dialog of a mark of an event: a note, with its text, saved before it is added */
static void mark_dialog(GtkWidget *dialog, void *name)
{
	tg_toggle_set(ui_button(dialog, _("_Note")), TRUE);
	gtk_editable_set_text(GTK_EDITABLE(ui_nth(dialog, GTK_TYPE_ENTRY, 0)), texts->mark);
	ui_settle();
	save(dialog, 0, name);
}

/* The five positions of COSC, 5 minutes each after 30 s of settling. In the fourth
 * the microphone is moved, and marked on the Trend */
static void guided(struct main_window *w)
{
	const int minutes = 5, settling = 30;
	set_up(w);
	ui_signal(w);
	ui_menu(w, _("Guided measurement…"));
	GtkWidget *window = ui_window(_("Guided measurement"));
	CHECK(window);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(ui_nth(window, GTK_TYPE_SPIN_BUTTON, 0)), minutes);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(ui_nth(window, GTK_TYPE_SPIN_BUTTON, 1)), settling);
	ui_click(ui_button(window, _("_Start")));
	for(int step = 0; w->guided_hold && w->guided_ui && guided_window_active(w) && step < 5; step++) {
		const struct movement *m = &regulated[w->live_position];
		CHECK(m->amp > 0);
		ui_click(ui_button(window, _("Start _measuring now")));
		int s = settling + 130;
		readings(w, m, 0, s);
		if(step == 2)
			save(window, 0, "guided");
		if(step == 3) {
			ui_expect_do(_("Mark on the Trend"), GTK_RESPONSE_ACCEPT, mark_dialog, "mark-dialog");
			ui_menu(w, _("Mark an event…"));
			CHECK(w->active_panel->trend->mark_count == 1 && !w->run_paused);
		}
		for(; s < 600 && !w->guided_hold; s += TREND_INTERVAL_S)
			readings(w, m, s, TREND_INTERVAL_S);
		CHECK(w->guided_hold); // the position is complete
	}
	ui_click(ui_button(window, _("_Close")));

	struct output_panel *run = ui_select_tab(w, 1);
	CHECK(run && run->trend->pos_rate[POS_CL].n > 100);
	show_page(run, "trend");
	show_last_reading(run);
	// The five positions and the graphs, without scrolling
	unscrolled = gtk_widget_get_ancestor(run->trend_drawing_area, GTK_TYPE_SCROLLED_WINDOW);
	save(right_side(run), 4, "trend");
	unscrolled = NULL;
	show_page(run, "correlations");
	save(right_side(run), 4, "correlations");
	ui_menu(w, _("Positional evaluation…"));
	window = ui_window(_("Positional evaluation"));
	CHECK(window);
	save(window, 0, "positional");
	ui_close_window(window);
}

static GtkTextBuffer *notes(struct main_window *w, int n)
{
	return gtk_text_view_get_buffer(
		GTK_TEXT_VIEW(ui_nth(notes_panel_widget(w->notes), GTK_TYPE_TEXT_VIEW, n)));
}

/* Three minutes in a position. The sound changes with the run on hold, until it is the only one
 * in the buffers. */
static void measure_position(struct main_window *w, const struct movement *m, int position)
{
	w->guided_hold = 1;
	movement = m[position];
	play(w, 20);
	ui_click(w->active_panel->clear_button);
	play(w, 65);
	play_until_close(w);
	w->guided_hold = 0;
	set_position(w, position);
	readings(w, &m[position], 60, 180);
	ui_click(w->snapshot_button);
}

static void save_dialog(GtkWidget *dialog, void *name)
{
	save(dialog, 0, name);
}

/* Choose everything, also the owner; the letterhead is checked, since it was set */
static void report_dialog(GtkWidget *dialog, void *name)
{
	CHECK(tg_toggle_get(ui_button(dialog, _("Workshop letterhead"))));
	tg_toggle_set(ui_button(dialog, _("Include the owner")), TRUE);
	ui_settle();
	save(dialog, 0, name);
}

/* An invented logo, wide as many are: a navy disc with a balance wheel and a bar beside it.
 * In the temporary folder, not in out_folder: that one's pictures go to the manual. */
static char *workshop_logo(void)
{
	const int width = 720, height = 240;
	cairo_surface_t *s = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, width, height);
	cairo_t *cr = cairo_create(s);
	cairo_set_source_rgb(cr, 0x0B / 255., 0x16 / 255., 0x22 / 255.);
	cairo_arc(cr, 120, 120, 110, 0, 2 * M_PI);
	cairo_fill(cr);
	cairo_set_source_rgb(cr, 1, 1, 1);
	cairo_set_line_width(cr, 14);
	cairo_arc(cr, 120, 120, 62, 0, 2 * M_PI);
	cairo_stroke(cr);
	for(int i = 0; i < 3; i++) {
		double a = i * M_PI / 3;
		cairo_move_to(cr, 120 - 62 * cos(a), 120 - 62 * sin(a));
		cairo_line_to(cr, 120 + 62 * cos(a), 120 + 62 * sin(a));
	}
	cairo_set_line_width(cr, 8);
	cairo_stroke(cr);
	cairo_set_source_rgb(cr, 0x1F / 255., 0x78 / 255., 0xD6 / 255.);
	cairo_rectangle(cr, 270, 70, 420, 40);
	cairo_fill(cr);
	cairo_set_source_rgb(cr, 0xD4 / 255., 0x35 / 255., 0x9F / 255.);
	cairo_rectangle(cr, 270, 135, 300, 30);
	cairo_fill(cr);
	cairo_destroy(cr);
	char *path = ui_path("workshop-logo.png");
	CHECK(cairo_surface_write_to_png(s, path) == CAIRO_STATUS_SUCCESS);
	cairo_surface_destroy(s);
	return path;
}

/* Settings > Report letterhead, filled in with the invented workshop, then saved as a picture */
static void letterhead_dialog(GtkWidget *dialog, void *name)
{
	tg_toggle_set(ui_button(dialog, _("Use my workshop's letterhead")), TRUE);
	const char *fields[] = {texts->company, texts->watchmaker, texts->phone, texts->email, texts->tax_id};
	for(int i = 0; i < (int)G_N_ELEMENTS(fields); i++)
		gtk_editable_set_text(GTK_EDITABLE(ui_nth(dialog, GTK_TYPE_ENTRY, i)), fields[i]);
	GtkWidget *view = ui_nth(dialog, GTK_TYPE_TEXT_VIEW, 0);
	CHECK(view);
	gtk_text_buffer_set_text(gtk_text_view_get_buffer(GTK_TEXT_VIEW(view)), texts->address, -1);
	char *logo = workshop_logo();
	ui_expect_file(_("Choose the logo"), logo);
	ui_click(ui_button(dialog, _("Choose…")));
	g_free(logo);
	gtk_window_set_focus(GTK_WINDOW(dialog), NULL);
	ui_settle();
	save(dialog, 0, name);
}

/* A watch before and after regulating it: two runs, and a snapshot of each position; the two
 * runs compared */
static void session(struct main_window *w)
{
	set_up(w);
	ui_signal(w);
	measure_position(w, received, POS_DU);
	measure_position(w, received, POS_CD);
	ui_click(w->stop_button);
	ui_click(w->record_button);
	measure_position(w, regulated, POS_DU);
	ui_click(w->stop_button);

	/* As if it had taken its time, until some minutes ago */
	const gint64 now = g_get_real_time() / G_USEC_PER_SEC;
	struct output_panel *last = NULL;
	for(int i = 1; i < ui_tabs(w); i++) {
		struct output_panel *op = ui_select_tab(w, i);
		struct snapshot *s = op->snst;
		gint64 start = now - (s->run == 1 ? 40 : 10) * 60;
		if(s->saved_state) {
			s->run_start = start;
			s->wall_time = start + (s->run == 1 ? 7 : 4) * 60;
			gtk_editable_set_text(GTK_EDITABLE(w->snapshot_name_entry), texts->run_names[s->run - 1]);
		} else {
			s->wall_time = start + 200 * s->snap;
			if(s->run == 2) last = op;
		}
	}
	CHECK(last && ui_tabs(w) == 6);

	const char *fields[] = {texts->project, "2026-014", texts->owner, "2021-05"};
	ui_menu(w, _("Project and notes panel"));
	GtkWidget *panel = notes_panel_widget(w->notes);
	gtk_widget_set_size_request(panel, 480, -1);
	for(int i = 0; i < (int)G_N_ELEMENTS(fields); i++)
		gtk_editable_set_text(GTK_EDITABLE(ui_nth(panel, GTK_TYPE_ENTRY, i)), fields[i]);
	gtk_text_buffer_set_text(notes(w, 0), texts->notes, -1);
	gtk_notebook_set_current_page(GTK_NOTEBOOK(w->notebook),
		gtk_notebook_page_num(GTK_NOTEBOOK(w->notebook), last->panel));
	ui_settle();
	gtk_text_buffer_set_text(notes(w, 1), texts->snapshot_notes, -1);
	GtkWidget *pages = ui_nth(panel, GTK_TYPE_STACK, 0);
	CHECK(pages);
	GtkWidget *project = gtk_widget_get_first_child(pages);
	GtkWidget *measurement = project ? gtk_widget_get_next_sibling(project) : NULL;
	CHECK(measurement && !gtk_widget_get_next_sibling(measurement));
	gtk_window_set_focus(GTK_WINDOW(w->window), NULL);
	gtk_stack_set_transition_type(GTK_STACK(pages), GTK_STACK_TRANSITION_TYPE_NONE);
	gtk_stack_set_visible_child(GTK_STACK(pages), project);
	ui_settle();
	save_part(panel, 0, 0, 640, "notes_project");
	gtk_stack_set_visible_child(GTK_STACK(pages), measurement);
	ui_settle();
	save_part(panel, 0, 0, 260, "notes_measurement");
	ui_menu(w, _("Project and notes panel"));
	save_part(w->window, 0, 0, 480, "tabs");

	// The two runs side by side; open, the report proposes the comparison too
	ui_menu(w, _("Compare runs…"));
	GtkWidget *compare = ui_window(_("Compare runs"));
	CHECK(compare);
	save(compare, 0, "compare");

	// The workshop's letterhead: in the report below too
	ui_expect_do(_("Report letterhead"), GTK_RESPONSE_ACCEPT, letterhead_dialog, "report-letterhead");
	ui_menu(w, _("Report letterhead…"));
	CHECK_DIALOGS_DONE();

	char *pdf = g_build_filename(out_folder, "pdf-export.pdf", NULL);
	g_remove(pdf);
	ui_expect_do(_("Export report"), GTK_RESPONSE_ACCEPT, report_dialog, "report-dialog");
	ui_expect_file(_("Export report"), pdf);
	ui_menu(w, _("Export report…"));
	CHECK(g_file_test(pdf, G_FILE_TEST_EXISTS));
	printf("  %s\n", pdf);
	g_free(pdf);
	ui_close_window(compare);
}

static int calibrating(struct main_window *w)
{
	return w->active_snapshot->calibrate;
}

static int not_calibrating(struct main_window *w)
{
	return !w->calibration_stop_pending && !w->active_snapshot->calibrate;
}

static void calibration(struct main_window *w)
{
	set_size(w);
	movement.amp = 0; // the quartz watch
	ui_watch.sound = quartz_sound;
	ui_play(w, 20);
	ui_menu(w, _("Start calibration"));
	ui_wait(w, calibrating);
	for(int i = 0; i < 600 && w->active_snapshot->cal_percent < 40; i++)
		ui_play(w, 1);
	CHECK(w->active_snapshot->cal_percent == 40);
	save(w->window, 0, "calibration");
	ui_expect("", GTK_RESPONSE_CANCEL); // it is not complete: keep the previous value
	ui_menu(w, _("Stop calibration"));
	ui_wait(w, not_calibrating);
}

static int ready(struct main_window *w)
{
	return !w->restart_audio;
}

static int half_played(struct main_window *w)
{
	UNUSED(w);
	return audio_file_position() > 50;
}

static void import_dialog(GtkWidget *dialog, void *name)
{
	GtkComboBox *channel = GTK_COMBO_BOX(ui_nth(dialog, GTK_TYPE_COMBO_BOX, 0));
	CHECK(gtk_combo_box_set_active_id(channel, "0"));
	ui_settle();
	save_dialog(dialog, name);
}

static void recording(struct main_window *w)
{
	set_up(w);
	char *path = ui_path("aurora_du.wav");
	ui_write_recording(path, 120, 2);
	ui_expect_file(_("Import recording"), path);
	ui_expect_do(_("Import recording"), GTK_RESPONSE_ACCEPT, import_dialog, "import-recording");
	ui_menu(w, _("Import recording…"));
	ui_wait(w, ready);
	ui_wait(w, half_played);
	file_player_update(w);
	save(w->file_player, 0, "recording-player");
	g_free(path);
}

/* ---- The pictures without text ---- */

static const char *strip_name;
static struct movement strip_movement;
static const char *only_scene; // NULL for all

static void run_scene(const char *name, void (*scene)(struct main_window *w))
{
	if(!only_scene || !strcmp(only_scene, name)) ui_run(name, scene);
}

static void strip(struct main_window *w)
{
	set_up(w);
	ui_signal(w); // a good one: the poor one would not be recognized
	movement = strip_movement;
	play(w, 20);
	ui_click(w->active_panel->clear_button);
	play(w, 65);
	ui_click(ui_button(w->active_panel->panel, _("Center")));
	GtkWidget *area = w->active_panel->paperstrip_drawing_area;
	ui_width(area);
	// Without the legend
	save_part(area, 0, 0, gtk_widget_get_height(area) - 34, strip_name);
}

static int expected_status;

static int has_status(struct main_window *w)
{
	ui_picture(w->active_panel->output_drawing_area);
	return w->active_panel->audio_status == expected_status;
}

static void save_icon(struct main_window *w, int status, const char *name)
{
	expected_status = status;
	ui_wait(w, has_status);
	save_part(w->active_panel->output_drawing_area, 0, 112, 0, name);
}

static void icons(struct main_window *w)
{
	set_size(w);
	movement.amp = movement.noise = 0;
	ui_play(w, 30); // silence: the level falls slowly
	save_icon(w, AUDIO_STATUS_NO_INPUT, "icon-no-input");
	movement.noise = 0.1;
	ui_play(w, 20);
	save_icon(w, AUDIO_STATUS_BPH_UNKNOWN, "icon-no-beat");
	set_up(w);
	ui_play(w, 2);
	save_icon(w, AUDIO_STATUS_BPH_UNCONFIRMED, "icon-other-beat");
	movement = regulated[POS_DU];
	ui_play(w, 20);
	save_icon(w, AUDIO_STATUS_OK, "icon-ok");
}

static void common(void)
{
	static const struct {
		const char *name;
		struct movement m;
	} strips[] = {
		{"strip-on-time", {0, 290, 0, STEADY}},
		{"strip-gains", {20, 290, 0, STEADY}},
		{"strip-loses", {-20, 290, 0, STEADY}},
		{"strip-beat-error", {0, 290, 3, STEADY}},
		{"strip-poor-signal", {4, 290, 0.2, 2, 0.08}},
	};
	for(int i = 0; i < (int)G_N_ELEMENTS(strips); i++) {
		strip_name = strips[i].name;
		strip_movement = strips[i].m;
		run_scene(strip_name, strip);
	}
	run_scene("icons", icons);
}

/* ---- */

/* As main() of the program does, for a language that need not be the one of the system */
static void set_language(void)
{
	g_setenv("LANGUAGE", texts->language, TRUE);
	g_setenv("LANG", texts->locale, TRUE);
	g_unsetenv("LC_ALL");
	g_unsetenv("LC_MESSAGES");
	setlocale(LC_MESSAGES, "");
	bindtextdomain(PACKAGE, "po/locale");
	bind_textdomain_codeset(PACKAGE, "UTF-8");
	textdomain(PACKAGE);
	// Not English by mistake, without the translations
	CHECK(!strcmp(texts->language, "en") == !strcmp(_("Quit"), "Quit"));
}

int main(int argc, char **argv)
{
	int is_common = argc > 2 && !strcmp(argv[1], "common"), found = is_common;
	for(int i = 0; argc > 2 && i < (int)G_N_ELEMENTS(all_texts); i++)
		if(!strcmp(argv[1], all_texts[i].language)) {
			texts = &all_texts[i];
			found = 1;
		}
	if(!found) {
		fprintf(stderr, "usage: %s en|es|de|common FOLDER [SCENE]\n", argv[0]);
		return 2;
	}
	out_folder = argv[2];
	only_scene = argc > 3 ? argv[3] : NULL;
	CHECK(!g_mkdir_with_parents(out_folder, 0755));
	ui_init();
	set_language();
	ui_before_start = sound_card;
	if(is_common)
		common();
	else {
		run_scene("measuring", measuring);
		run_scene("guided", guided);
		run_scene("session", session);
		run_scene("calibration", calibration);
		run_scene("recording", recording);
	}
	ui_finish();
	return 0;
}
