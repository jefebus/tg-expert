/*
    tg-expert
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

/* Tools > Compare runs: a window, beside the main one, with two runs side by
 * side, before and after (compare.c): by position and over the whole run, each
 * change in green when it is better and in red when it is worse. The runs are
 * the closed ones and the one being recorded; the window follows the readings
 * of the latter, and the runs as they are closed, combined or deleted. */

#include "interface_internal.h"

#define COLOR_BETTER "#2e7d32"
#define COLOR_WORSE "#c62828"
#define COLOR_DIM "#888888"

/* A run that can be compared: its tab, or NULL for the one being recorded */
struct compare_choice {
	int number;
	GtkWidget *tab;
};

struct compare_ui {
	struct main_window *w;
	GtkWidget *window, *before_combo, *after_combo, *content;
	struct compare_choice *runs;
	int count;
	gchar *signature;	       // the runs offered: when it changes, the choices are made again
	int before_count, after_count; // readings shown: when they change, the table is made again
	int updating;
};

static struct output_panel *tab_op(GtkWidget *tab)
{
	return g_object_get_data(G_OBJECT(tab), "op-pointer");
}

static int by_number(const void *x, const void *y)
{
	const struct compare_choice *a = x, *b = y;
	return (a->number > b->number) - (a->number < b->number);
}

/* The runs of the session in the order recorded, with the one being recorded last */
static int session_runs(struct main_window *w, struct compare_choice **runs)
{
	GtkWidget **tabs;
	const struct snapshot **snaps;
	int n = session_tabs(w, &tabs, &snaps);
	*runs = g_new0(struct compare_choice, n + 2);
	int k = 0;
	for(int i = 0; i < n; i++)
		if(snaps[i]->saved_state) (*runs)[k++] = (struct compare_choice){snaps[i]->run, tabs[i]};
	g_free(tabs);
	g_free(snaps);
	qsort(*runs, k, sizeof(**runs), by_number);
	if(w->recording) (*runs)[k++] = (struct compare_choice){w->run_number, NULL};
	return k;
}

static gchar *runs_signature(const struct compare_choice *runs, int n)
{
	GString *s = g_string_new(NULL);
	for(int i = 0; i < n; i++)
		g_string_append_printf(s, "%d:%p;", runs[i].number, (void *)runs[i].tab);
	return g_string_free(s, FALSE);
}

static const struct trend *choice_trend(struct compare_ui *ui, int i)
{
	if(i < 0 || i >= ui->count) return NULL;
	if(!ui->runs[i].tab) return ui->w->active_panel ? ui->w->active_panel->trend : NULL;
	struct output_panel *op = tab_op(ui->runs[i].tab);
	return op ? op->trend : NULL;
}

static gchar *choice_title(struct compare_ui *ui, int i)
{
	const struct compare_choice *c = &ui->runs[i];
	gchar *title = c->tab ? measurement_title(tab_op(c->tab)->snst,
					g_object_get_data(G_OBJECT(c->tab), "tab-name"))
			      : measurement_run_title(c->number);
	if(c->tab) return title;
	/* TRANSLATORS: Compare runs: the run being recorded; %s is "Run 3" */
	gchar *s = g_strdup_printf(_("%s (in progress)"), title);
	g_free(title);
	return s;
}

static void add_text(GtkWidget *box, const char *format, ...)
{
	va_list args;
	va_start(args, format);
	char *text = g_markup_vprintf_escaped(format, args);
	va_end(args);
	GtkWidget *l = gtk_label_new(NULL);
	gtk_label_set_markup(GTK_LABEL(l), text);
	gtk_label_set_xalign(GTK_LABEL(l), 0);
	gtk_label_set_wrap(GTK_LABEL(l), TRUE);
	gtk_label_set_max_width_chars(GTK_LABEL(l), 80);
	tg_box_pack(GTK_BOX(box), l, FALSE, FALSE, 0);
	g_free(text);
}

/* The columns of the table: the row, then the time and the three quantities,
 * each before, after and (but the time) the change. The rate has one more: how
 * much closer to 0 it came, since a rate from +10 to −3 s/d changes by −13 and
 * gets 7 s/d better. */
enum {
	COL_LABEL = 0,
	COL_TIME = 1, // before, after
	COL_RATE = 3, // before, after, change, closer to 0
	COL_AMP = 7,  // before, after, change
	COL_BE = 10,
	COLUMNS = 13
};

static GtkWidget *cell(GtkWidget *grid, int col, int row, float xalign, const char *markup)
{
	GtkWidget *l = gtk_label_new(NULL);
	gtk_label_set_markup(GTK_LABEL(l), markup);
	gtk_label_set_xalign(GTK_LABEL(l), xalign);
	// A little room before each group of columns
	if(col == COL_TIME || col == COL_RATE || col == COL_AMP || col == COL_BE)
		gtk_widget_set_margin_start(l, 16);
	gtk_grid_attach(GTK_GRID(grid), l, col, row, 1, 1);
	return l;
}

static GtkWidget *cellf(GtkWidget *grid, int col, int row, float xalign, const char *format, ...)
{
	va_list args;
	va_start(args, format);
	char *text = g_markup_vprintf_escaped(format, args);
	va_end(args);
	GtkWidget *l = cell(grid, col, row, xalign, text);
	g_free(text);
	return l;
}

/* A number, with figures of the same width so that the columns line up */
static void number(GtkWidget *grid, int col, int row, const char *color, const char *text)
{
	if(color)
		cellf(grid, col, row, 1, "<span font_features=\"tnum\" foreground=\"%s\">%s</span>",
			color, text);
	else
		cellf(grid, col, row, 1, "<span font_features=\"tnum\">%s</span>", text);
}

/* A quantity before, after and its change, in green if it got better and in red if
 * worse. For a rate (or a difference between positions) the colour goes on how much
 * closer to 0 it came, after the change. */
static void value_cells(GtkWidget *grid, int col, int row, int quantity, const struct compare_value *v)
{
	char before[24], after[24], change[24], closer[24];
	compare_cells(quantity, v, before, after, change, sizeof(before));
	int d = compare_direction(quantity, v);
	const char *color = d > 0 ? COLOR_BETTER : d < 0 ? COLOR_WORSE
							 : NULL;
	int rate = quantity == COMPARE_RATE || quantity == COMPARE_SPREAD;
	number(grid, col, row, NULL, before);
	number(grid, col + 1, row, NULL, after);
	number(grid, col + 2, row, rate ? NULL : color, change);
	if(!rate) return;
	compare_toward_zero(v, closer, sizeof(closer));
	number(grid, col + 3, row, color, closer);
}

static void time_cells(GtkWidget *grid, int row, const struct compare_row *r)
{
	char a[32] = "\xE2\x80\x94", b[32] = "\xE2\x80\x94";
	if(r->before_s > 0) format_duration(a, sizeof(a), r->before_s);
	if(r->after_s > 0) format_duration(b, sizeof(b), r->after_s);
	number(grid, COL_TIME, row, NULL, a);
	number(grid, COL_TIME + 1, row, NULL, b);
}

static void rule(GtkWidget *grid, int row)
{
	GtkWidget *sep = gtk_separator_new(GTK_ORIENTATION_HORIZONTAL);
	gtk_widget_set_margin_top(sep, 2);
	gtk_widget_set_margin_bottom(sep, 2);
	gtk_grid_attach(GTK_GRID(grid), sep, 0, row, COLUMNS, 1);
}

/* The two rows of headings: the quantities, then before, after and change */
static int headings(GtkWidget *grid)
{
	const struct {
		int col, span;
		const char *title;
	} groups[] = {
		/* TRANSLATORS: Compare runs: heading of the columns of the time measured */
		{COL_TIME, 2, N_("Time")},
		/* TRANSLATORS: Compare runs: heading of the columns of the rate */
		{COL_RATE, 4, N_("Rate (s/d)")},
		/* TRANSLATORS: Compare runs: heading of the columns of the amplitude */
		{COL_AMP, 3, N_("Amplitude (\xC2\xB0)")},
		/* TRANSLATORS: Compare runs: heading of the columns of the beat error */
		{COL_BE, 3, N_("Beat error (ms)")},
	};
	for(size_t i = 0; i < G_N_ELEMENTS(groups); i++) {
		GtkWidget *l = cellf(grid, groups[i].col, 0, 0.5, "<b>%s</b>", _(groups[i].title));
		g_object_ref(l);
		gtk_grid_remove(GTK_GRID(grid), l);
		gtk_grid_attach(GTK_GRID(grid), l, groups[i].col, 0, groups[i].span, 1);
		g_object_unref(l);
		for(int k = 0; k < groups[i].span; k++) {
			/* TRANSLATORS: Compare runs: column headings under each quantity: the
			 * first run, the second one, the change from the first to the second and,
			 * for the rate, how much closer to 0 it came. Short */
			const char *sub[] = {_("Before"), _("After"), _("Change"), _("Closer to 0")};
			cellf(grid, groups[i].col + k, 1, 1, "<span foreground=\"" COLOR_DIM "\">%s</span>",
				sub[k]);
		}
	}
	rule(grid, 2);
	return 3;
}

static void section(GtkWidget *grid, int row, const char *title)
{
	GtkWidget *l = cellf(grid, COL_LABEL, row, 0, "<b>%s</b>", title);
	gtk_widget_set_margin_top(l, 6);
}

/* A row: its name, its time and the three quantities */
static void row_cells(GtkWidget *grid, int row, const char *name, const struct compare_row *r)
{
	cellf(grid, COL_LABEL, row, 0, "%s", name);
	time_cells(grid, row, r);
	value_cells(grid, COL_RATE, row, COMPARE_RATE, &r->rate);
	value_cells(grid, COL_AMP, row, COMPARE_AMP, &r->amp);
	value_cells(grid, COL_BE, row, COMPARE_BE, &r->be);
}

/* One table, with the positions and then the whole run under the same columns */
static void build_table(struct compare_ui *ui, const struct run_comparison *c)
{
	GtkWidget *grid = gtk_grid_new();
	gtk_grid_set_column_spacing(GTK_GRID(grid), 10);
	gtk_grid_set_row_spacing(GTK_GRID(grid), 3);
	int row = headings(grid);
	if(c->named_positions) {
		/* TRANSLATORS: Compare runs: heading of the rows of the positions */
		section(grid, row++, _("By position"));
		for(int i = 0; i < c->position_count; i++, row++)
			row_cells(grid, row, positional_position_name(c->positions[i].position),
				&c->positions[i]);
		rule(grid, row++);
	}
	/* TRANSLATORS: Compare runs: heading of the rows of the whole runs */
	section(grid, row++, _("Whole run"));
	/* TRANSLATORS: Compare runs: all the settled readings of the run */
	row_cells(grid, row++, _("All the readings"), &c->whole);
	const struct compare_value *m = &c->mean_of_positions, *l = &c->largest_difference;
	if(m->before_ok || m->after_ok) {
		/* TRANSLATORS: Compare runs: the average daily rate of the positions */
		cellf(grid, COL_LABEL, row, 0, "%s", _("Mean of the positions"));
		value_cells(grid, COL_RATE, row++, COMPARE_RATE, m);
	}
	if(l->before_ok || l->after_ok) {
		/* TRANSLATORS: Compare runs: the largest difference of rate between positions */
		cellf(grid, COL_LABEL, row, 0, "%s", _("Largest difference between positions"));
		value_cells(grid, COL_RATE, row++, COMPARE_SPREAD, l);
	}
	tg_box_pack(GTK_BOX(ui->content), grid, FALSE, FALSE, 0);
	add_text(ui->content, "<small><span foreground=\"" COLOR_DIM "\">%s</span></small>",
		_("Change is calculated as the after value minus the before value. For "
		  "example, a rate changing from +10 to \xE2\x88\x92"
		  "3 s/d has a change of "
		  "\xE2\x88\x92"
		  "13. “Closer to 0” indicates how much nearer the rate, or the "
		  "difference between positions, is to 0; in this example, +7. Green "
		  "indicates improvement (a rate closer to 0, higher amplitude, or "
		  "smaller beat error); red indicates deterioration. “By position” "
		  "shows the average positional evaluation for each run, while “Whole "
		  "run” includes all settled readings."));
}

static void build_content(struct compare_ui *ui)
{
	container_clear(ui->content);
	int a = gtk_combo_box_get_active(GTK_COMBO_BOX(ui->before_combo));
	int b = gtk_combo_box_get_active(GTK_COMBO_BOX(ui->after_combo));
	const struct trend *ta = choice_trend(ui, a), *tb = choice_trend(ui, b);
	ui->before_count = ta ? ta->count : -1;
	ui->after_count = tb ? tb->count : -1;
	struct run_comparison c;
	if(ui->count < 2)
		add_text(ui->content, "%s",
			_("Two runs are needed: record or open a session with more than one."));
	else if(a == b)
		add_text(ui->content, "%s", _("Choose two different runs."));
	else if(!compare_runs(ta, tb, &c))
		add_text(ui->content, "%s", _("Neither run has readings to compare."));
	else
		build_table(ui, &c);
	tg_show_all(ui->content);
}

static void choice_changed(struct compare_ui *ui)
{
	if(!ui->updating) build_content(ui);
}

/* The run number chosen in a list, or -1 */
static int chosen_number(const struct compare_ui *ui, GtkWidget *combo)
{
	if(!ui->runs || !combo) return -1;
	int i = gtk_combo_box_get_active(GTK_COMBO_BOX(combo));
	return i >= 0 && i < ui->count ? ui->runs[i].number : -1;
}

static int run_index(const struct compare_ui *ui, int number)
{
	for(int i = 0; i < ui->count; i++)
		if(ui->runs[i].number == number) return i;
	return -1;
}

/* By default the run shown, after the one recorded before it */
static void default_choice(const struct compare_ui *ui, int *a, int *b)
{
	struct main_window *w = ui->w;
	GtkWidget *shown = gtk_notebook_get_nth_page(GTK_NOTEBOOK(w->notebook),
		gtk_notebook_get_current_page(GTK_NOTEBOOK(w->notebook)));
	*b = ui->count - 1;
	for(int i = 0; i < ui->count; i++)
		if(ui->runs[i].tab ? ui->runs[i].tab == shown : shown == w->active_panel->panel)
			*b = i;
	*a = *b - 1;
	if(*b == 0) { // the first run shown: it is the one before
		*a = 0;
		*b = ui->count > 1 ? 1 : 0;
	}
}

/* The runs offered, keeping the choice by run number */
static void fill_choices(struct compare_ui *ui)
{
	int before = chosen_number(ui, ui->before_combo);
	int after = chosen_number(ui, ui->after_combo);
	g_free(ui->runs);
	ui->count = session_runs(ui->w, &ui->runs);
	g_free(ui->signature);
	ui->signature = runs_signature(ui->runs, ui->count);

	ui->updating = 1;
	GtkWidget *combos[2] = {ui->before_combo, ui->after_combo};
	for(int k = 0; k < 2; k++) {
		gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(combos[k]));
		for(int i = 0; i < ui->count; i++) {
			gchar *title = choice_title(ui, i);
			gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(combos[k]), title);
			g_free(title);
		}
	}
	int a = run_index(ui, before), b = run_index(ui, after);
	if(a < 0 || b < 0) default_choice(ui, &a, &b);
	gtk_combo_box_set_active(GTK_COMBO_BOX(ui->before_combo), ui->count ? a : -1);
	gtk_combo_box_set_active(GTK_COMBO_BOX(ui->after_combo), ui->count ? b : -1);
	ui->updating = 0;
	build_content(ui);
}

void compare_window_update(struct main_window *w)
{
	struct compare_ui *ui = w->compare_ui;
	if(!ui) return;
	struct compare_choice *runs;
	int n = session_runs(w, &runs);
	gchar *signature = runs_signature(runs, n);
	g_free(runs);
	int changed = g_strcmp0(signature, ui->signature) != 0;
	g_free(signature);
	if(changed) {
		fill_choices(ui);
		return;
	}
	// The run being recorded got readings, or a Trend was edited
	const struct trend *ta = choice_trend(ui, gtk_combo_box_get_active(GTK_COMBO_BOX(ui->before_combo)));
	const struct trend *tb = choice_trend(ui, gtk_combo_box_get_active(GTK_COMBO_BOX(ui->after_combo)));
	if((ta ? ta->count : -1) != ui->before_count || (tb ? tb->count : -1) != ui->after_count)
		build_content(ui);
}

int compare_window_choice(const struct main_window *w, int *before, int *after)
{
	const struct compare_ui *ui = w->compare_ui;
	if(!ui) return 0;
	int a = gtk_combo_box_get_active(GTK_COMBO_BOX(ui->before_combo));
	int b = gtk_combo_box_get_active(GTK_COMBO_BOX(ui->after_combo));
	if(a < 0 || b < 0 || a >= ui->count || b >= ui->count || a == b) return 0;
	*before = ui->runs[a].number;
	*after = ui->runs[b].number;
	return 1;
}

static void window_destroyed(GtkWidget *window, struct compare_ui *ui)
{
	UNUSED(window);
	ui->w->compare_ui = NULL;
	g_free(ui->runs);
	g_free(ui->signature);
	g_free(ui);
}

void compare_window_open(struct main_window *w)
{
	if(w->compare_ui) {
		gtk_window_present(GTK_WINDOW(w->compare_ui->window));
		return;
	}
	struct compare_ui *ui = g_new0(struct compare_ui, 1);
	ui->w = w;
	w->compare_ui = ui;
	GtkWidget *window = gtk_window_new();
	ui->window = window;
	/* TRANSLATORS: title of the window of Tools > Compare runs */
	gtk_window_set_title(GTK_WINDOW(window), _("Compare runs"));
	gtk_window_set_transient_for(GTK_WINDOW(window), GTK_WINDOW(w->window));
	gtk_window_set_destroy_with_parent(GTK_WINDOW(window), TRUE);
	g_signal_connect(window, "destroy", G_CALLBACK(window_destroyed), ui);

	GtkWidget *outer = gtk_box_new(GTK_ORIENTATION_VERTICAL, TG_SPACE_MD);
	tg_set_margin(outer, TG_SPACE_LG);
	tg_container_add(window, outer);
	GtkWidget *choose = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, TG_SPACE_SM);
	/* TRANSLATORS: Compare runs: the run measured first, as received */
	tg_box_pack(GTK_BOX(choose), gtk_label_new(_("Before")), FALSE, FALSE, 0);
	ui->before_combo = gtk_combo_box_text_new();
	tg_box_pack(GTK_BOX(choose), ui->before_combo, FALSE, FALSE, 0);
	/* TRANSLATORS: Compare runs: the run measured later, after the service */
	GtkWidget *after = gtk_label_new(_("After"));
	gtk_widget_set_margin_start(after, TG_SPACE_LG);
	tg_box_pack(GTK_BOX(choose), after, FALSE, FALSE, 0);
	ui->after_combo = gtk_combo_box_text_new();
	tg_box_pack(GTK_BOX(choose), ui->after_combo, FALSE, FALSE, 0);
	tg_box_pack(GTK_BOX(outer), choose, FALSE, FALSE, 0);
	g_signal_connect_swapped(ui->before_combo, "changed", G_CALLBACK(choice_changed), ui);
	g_signal_connect_swapped(ui->after_combo, "changed", G_CALLBACK(choice_changed), ui);

	ui->content = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
	tg_box_pack(GTK_BOX(outer), ui->content, TRUE, TRUE, 0);

	GtkWidget *buttons = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, TG_SPACE_SM);
	gtk_widget_set_halign(buttons, GTK_ALIGN_END);
	GtkWidget *close = gtk_button_new_with_mnemonic(_("_Close"));
	g_signal_connect_swapped(close, "clicked", G_CALLBACK(gtk_window_destroy), window);
	tg_container_add(buttons, close);
	tg_box_pack(GTK_BOX(outer), buttons, FALSE, FALSE, 0);

	fill_choices(ui);
	tg_show_all(window);
}
