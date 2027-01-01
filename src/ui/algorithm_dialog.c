/*
    tg-expert
    Copyright (C) 2026 jefebus

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License version 2 as
    published by the Free Software Foundation.
*/

/* The algorithm configuration dialog. The parameters, their ranges and their
 * storage are in algorithm_settings.c. */

#include "tg.h"

enum {
	RESPONSE_RESET = 1
};

/* What each parameter does, for its tooltip */
static const char *const parameter_help[ALG_COUNT] = {
	[ALG_FILTER] = N_(
		"Sets the cutoff for both the raw-audio high-pass and the tick-envelope low-pass. Raising it rejects more low-frequency vibration but preserves finer detail in the envelope."),
	[ALG_NOISE_THRESHOLD] = N_(
		"Mutes audio where the windowed energy exceeds this multiple of the reference level. Higher values mute less; use a higher value if strong, genuine ticks are being removed. Full mode only."),
	[ALG_NOISE_WINDOW] = N_(
		"Sets how much audio is combined into each local energy measurement. A longer window spreads the influence of a short impact over more time. Full mode only."),
	[ALG_NOISE_SEGMENT] = N_(
		"Takes the highest local energy in each segment, then uses the median of those peaks as the reference. Longer segments mean fewer reference measurements per analysis block. Full mode only."),
	[ALG_GUESS_SEARCH] = N_(
		"With manual BPH, searches this far on either side of the expected tic-to-tic interval. Widen it if a clock gains or loses enough to put the true period outside the window. This setting also affects automatic BPH checks."),
	[ALG_PERIOD_REFINE] = N_(
		"After finding the initial period, searches this far around each predicted correlation peak. Widen only if the correct peak falls outside the window; a wider search can pick a neighboring peak."),
	[ALG_HARMONIC] = N_(
		"A shorter candidate period must exceed this percentage of the original correlation peak to be accepted. Higher values make Auto less willing to choose the shorter period."),
	[ALG_DOUBLE_TRIGGER] = N_(
		"Compares the correlation near 1.5 times the candidate period with the peak at the candidate period. A value below this threshold triggers a check for a doubled period. Raising the threshold makes that check more likely."),
	[ALG_BE_SEARCH] = N_(
		"Looks for the opposite beat near halfway through the measured cycle. Widen it if tic and toc are genuinely uneven; a steady gain or loss is not a reason to widen it."),
	[ALG_TIC_SMOOTH] = N_(
		"Smooths the combined tic/toc envelope before choosing its timing reference. More smoothing reduces fine detail but can shift the point used for alignment."),
	[ALG_TRIM] = N_(
		"When combining repeated cycles into one waveform, discards the highest values at each phase position before averaging. Higher values reject more isolated spikes, but unusual loud beats contribute less to the result."),
	[ALG_EVENT_SEARCH] = N_(
		"Searches this far around each predicted tick for a trace dot. A wider window may recover missing dots or pick another peak from the same tick. It does not widen the initial rate search."),
	[ALG_AMP_SMOOTH] = N_(
		"Sets the smoothing window used before looking for lift pulses. A wider window can reduce ripples but can also merge nearby acoustic features."),
	[ALG_AMP_SMOOTH_STRENGTH] = N_(
		/* xgettext:no-c-format */
		"Controls smoothing before looking for lift pulses. 0% uses the unsmoothed waveform; 100% uses the full smoothing. Higher values can reduce ripples but may also merge nearby acoustic features, such as a short unlocking sound with the impulse after it."),
	[ALG_AMP_FALL_THRESHOLD] = N_(
		"Bounds each pulse group near a beat at this percentage of its peak; groups weaker than this percentage of the strongest one are ignored. The tic and toc groups giving the most consistent amplitude are used, and the first local maximum of each is the amplitude endpoint. If no group can be separated, amplitude is unavailable."),
	[ALG_AMP_ONSET_GAP] = N_(
		"A sound that falls back to the background level for this long before the beat is a separate sound, not the start of the lift. Unlocking and impulse are one continuous sound; a longer value accepts more of an early sound as part of it."),
	[ALG_AMP_ONSET_BURST] = N_(
		/* xgettext:no-c-format */
		"A sound shorter than this percentage of the shortest possible lift time (the one of a 360° amplitude), followed by a silence, is skipped as noise before the beat, and the lift onset is searched after it. 0% turns this off. Higher values skip longer sounds, which can skip a weak but real unlocking."),
	[ALG_AMP_INITIAL] = N_(
		"Sets the starting signal threshold relative to the strongest point in the smoothed waveform. The background-based threshold takes precedence if it is higher."),
	[ALG_AMP_NOISE] = N_(
		"Sets a threshold from the estimated background level. Raising it makes weak features less likely to be accepted as lift pulses."),
	[ALG_AMP_LIMIT] = N_(
		"Stops the search when the trial signal threshold reaches this percentage of the waveform peak. Raising it allows the detector to try higher thresholds; it does not raise the maximum balance amplitude."),
	[ALG_AMP_MIN] = N_(
		"Rejects a result if either the tic or toc amplitude estimate does not exceed this value. Lowering it can admit a weaker swing, but it does not improve pulse detection."),
	[ALG_AMP_DIFFERENCE] = N_(
		"Accepts a pulse pair only if the two inferred amplitudes differ by less than this value. Raising it permits more disagreement; it does not make the estimates more accurate."),
	[ALG_CAL_COUNT] = N_(
		"Number of accepted reference-pulse observations used for the calibration fit."),
	[ALG_CAL_EDGE] = N_(
		"Rising-edge threshold as a percentage of the difference between the background and the folded pulse peak."),
	[ALG_CAL_INTERVAL] = N_("Minimum time in seconds between accepted calibration observations."),
	[ALG_CAL_PRECISION] = N_(
		"Accepts the calibration fit only when its estimated uncertainty is below this value in seconds per day."),
	[ALG_CAL_LOCK_LOW] = N_(
		"Lower position within the folded second for the reference pulse peak and rising edge."),
	[ALG_CAL_LOCK_HIGH] = N_("Upper position within the folded second for the reference pulse peak."),
};

/* Read the spin buttons and save them (algorithm_settings_save); the
 * algorithm restarts if something changed. Returns 0 if nothing was saved. */
static int save_algorithm_settings(struct main_window *w, GtkWidget **spins, int light)
{
	double values[ALG_COUNT];
	gboolean calibration_edits[ALG_COUNT] = {0};
	memcpy(values, algorithm_parameters, sizeof(values));
	for(int i = 0; i < ALG_COUNT; i++) {
		if(!spins[i]) continue;
		if(i >= ALG_CAL_COUNT)
			calibration_edits[i] =
				g_object_get_data(G_OBJECT(spins[i]), "calibration-edited") != NULL;
		if(i < ALG_CAL_COUNT || calibration_edits[i])
			gtk_spin_button_update(GTK_SPIN_BUTTON(spins[i]));
		if(i < ALG_CAL_COUNT || calibration_edits[i])
			values[i] = gtk_spin_button_get_value(GTK_SPIN_BUTTON(spins[i]));
	}
	int changed;
	int ok = algorithm_settings_save(w, values, calibration_edits, light, &changed);
	if(ok && changed) request_algorithm_restart(w, light);
	return ok;
}

static void set_expert_visibility(GtkWidget *button, GPtrArray *items)
{
	for(guint i = 0; i < items->len; i++)
		gtk_widget_set_visible(
			g_ptr_array_index(items, i), tg_toggle_get(button));
}

static void set_light_notice(GtkWidget *button, GtkWidget *notice)
{
	gtk_widget_set_visible(notice, tg_toggle_get(button));
}

static void set_light_parameter_sensitive(GtkWidget *button, GtkWidget *line)
{
	gtk_widget_set_sensitive(line, !tg_toggle_get(button));
}

static void set_calibration_editable(GtkWidget *button, GtkWidget **spins)
{
	for(int i = ALG_CAL_COUNT; i < ALG_COUNT; i++)
		gtk_widget_set_sensitive(spins[i], tg_toggle_get(button));
}

static void mark_calibration_edited(GtkEditable *editable, gpointer data)
{
	UNUSED(data);
	g_object_set_data(G_OBJECT(editable), "calibration-edited", GINT_TO_POINTER(1));
}

static GtkWidget *help_label(const char *text)
{
	GtkWidget *label = gtk_label_new(text);
	gtk_label_set_xalign(GTK_LABEL(label), 0);
	gtk_label_set_wrap(GTK_LABEL(label), TRUE);
	gtk_label_set_max_width_chars(GTK_LABEL(label), 65);
	gtk_widget_set_hexpand(label, TRUE);
	gtk_widget_add_css_class(label, "dim-label");
	return label;
}

static void set_parameter_highlight(GtkWidget *label, int modified)
{
	GtkStyleContext *style = gtk_widget_get_style_context(label);
	if(modified)
		gtk_style_context_add_class(style, TG_CLASS_MODIFIED);
	else
		gtk_style_context_remove_class(style, TG_CLASS_MODIFIED);
}

static void update_parameter_highlight(GtkSpinButton *spin, GtkWidget *label)
{
	int index = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(label), "algorithm-parameter")) - 1;
	const struct algorithm_parameter_info *p = &algorithm_parameter_info[index];
	set_parameter_highlight(
		label, fabs(gtk_spin_button_get_value(spin) - p->initial) > p->step * 1e-6);
}

static void update_light_highlight(GtkWidget *light, GtkWidget *label)
{
	set_parameter_highlight(label, tg_toggle_get(light));
}

struct algorithm_dialog {
	struct main_window *window;
	GtkWidget *spins[ALG_COUNT];
	GtkWidget *light;
	GtkWidget *light_notice;
	GtkWidget *calibration_expert;
	GPtrArray *expert_items; // shown only with Show Expert settings
	GtkWidget *previous_tab;
};

static void algorithm_dialog_response(
	GtkDialog *dialog, int response, struct algorithm_dialog *state)
{
	if(response == RESPONSE_RESET) {
		tg_toggle_set(GTK_WIDGET(state->light), FALSE);
		for(int i = 0; i < ALG_COUNT; i++)
			if((i < ALG_CAL_COUNT ||
				   tg_toggle_get(GTK_WIDGET(state->calibration_expert))) &&
				state->spins[i])
				gtk_spin_button_set_value(GTK_SPIN_BUTTON(state->spins[i]),
					algorithm_parameter_info[i].initial);
	} else if(response == GTK_RESPONSE_APPLY || response == GTK_RESPONSE_OK) {
		if(save_algorithm_settings(state->window, state->spins,
			   tg_toggle_get(GTK_WIDGET(state->light))) &&
			response == GTK_RESPONSE_OK)
			tg_window_destroy(GTK_WIDGET(dialog));
	} else
		tg_window_destroy(GTK_WIDGET(dialog));
}

static void algorithm_dialog_destroy(GtkWidget *dialog, struct algorithm_dialog *state)
{
	UNUSED(dialog);
	struct main_window *w = state->window;
	w->algorithm_dialog = NULL;
	algorithm_dialog_state_changed(w);
	if(state->previous_tab) {
		if(!gtk_widget_in_destruction(w->window)) {
			int current = gtk_notebook_get_current_page(GTK_NOTEBOOK(w->notebook));
			int live = gtk_notebook_page_num(
				GTK_NOTEBOOK(w->notebook), w->active_panel->panel);
			int previous = gtk_notebook_page_num(
				GTK_NOTEBOOK(w->notebook), state->previous_tab);
			if(current == live && previous >= 0)
				gtk_notebook_set_current_page(GTK_NOTEBOOK(w->notebook), previous);
		}
		g_object_unref(state->previous_tab);
	}
}

/* The Basic page: the light algorithm */
static void add_basic_page(struct algorithm_dialog *state, GtkWidget *tabs)
{
	// Changed parameters are highlighted by the class TG_CLASS_MODIFIED (style.css)
	GtkWidget *basic = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
	tg_set_margin(basic, 8);
	GtkWidget *light = gtk_check_button_new_with_label(_("Light algorithm"));
	state->light = light;
	tg_toggle_set(GTK_WIDGET(light), state->window->is_light);
	// GTK 4: the label is not a child to style, the button itself is
	g_signal_connect_object(light, "toggled", G_CALLBACK(update_light_highlight), light, 0);
	update_light_highlight(light, light);
	tg_box_pack(GTK_BOX(basic), light, FALSE, FALSE, 0);
	char *light_description = g_strdup_printf("%s\n%s",
		_("Light reduces CPU load by processing half the audio samples, using shorter analysis windows and skipping noise suppression. Results update faster but are less stable and more sensitive to noise."),
		_("Default: Full"));
	gtk_widget_set_tooltip_text(light, light_description);
	g_free(light_description);
	gtk_notebook_append_page(GTK_NOTEBOOK(tabs), basic, gtk_label_new(_("Basic")));
}

/* The value of parameter i */
static GtkWidget *create_parameter_spin(int i)
{
	const struct algorithm_parameter_info *p = &algorithm_parameter_info[i];
	GtkWidget *spin = gtk_spin_button_new_with_range(p->min, p->max, p->step);
	gtk_spin_button_set_digits(GTK_SPIN_BUTTON(spin), p->digits);
	gtk_spin_button_set_numeric(GTK_SPIN_BUTTON(spin), TRUE);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(spin), algorithm_parameters[i]);
	if(p->group == GROUP_CALIBRATION)
		g_signal_connect(spin, "changed", G_CALLBACK(mark_calibration_edited), NULL);
	return spin;
}

/* The name of parameter i and its value, with their tooltip */
static GtkWidget *create_parameter_row(struct algorithm_dialog *state, int i)
{
	const struct algorithm_parameter_info *p = &algorithm_parameter_info[i];
	GtkWidget *row = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	GtkWidget *line = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
	GtkWidget *label = gtk_label_new(_(p->label));
	gtk_label_set_xalign(GTK_LABEL(label), 0);
	gtk_label_set_wrap(GTK_LABEL(label), TRUE);
	gtk_label_set_max_width_chars(GTK_LABEL(label), 38);
	gtk_widget_set_hexpand(label, TRUE);
	tg_box_pack(GTK_BOX(line), label, TRUE, TRUE, 0);
	tg_box_pack(GTK_BOX(row), line, FALSE, FALSE, 0);

	GtkWidget *spin = state->spins[i] = create_parameter_spin(i);
	gtk_label_set_mnemonic_widget(GTK_LABEL(label), spin);
	tg_box_pack_end(GTK_BOX(line), spin, FALSE, FALSE, 0);
	if(algorithm_parameter_noise(i)) {
		set_light_parameter_sensitive(state->light, line);
		g_signal_connect_object(state->light, "toggled",
			G_CALLBACK(set_light_parameter_sensitive), line, 0);
	}
	char *text = g_strdup_printf(
		_("%s\nDefault: %.*f"), _(parameter_help[i]), p->digits, p->initial);
	gtk_widget_set_tooltip_text(spin, text);
	gtk_widget_set_tooltip_text(label, text);
	g_free(text);
	g_object_set_data(G_OBJECT(label), "algorithm-parameter", GINT_TO_POINTER(i + 1));
	g_signal_connect_object(
		spin, "value-changed", G_CALLBACK(update_parameter_highlight), label, 0);
	update_parameter_highlight(GTK_SPIN_BUTTON(spin), label);
	return row;
}

/* The parameters of a group with this expert level, in group_box. Returns
 * how many, and their rows if rows is not NULL. */
static int add_parameter_rows(struct algorithm_dialog *state, GtkWidget *group_box, int group,
	int expert, GtkWidget **rows)
{
	int n = 0;
	for(int i = 0; i < ALG_COUNT; i++) {
		const struct algorithm_parameter_info *p = &algorithm_parameter_info[i];
		if(p->group != group || p->expert != expert || !algorithm_parameter_editable(i))
			continue;
		GtkWidget *row = create_parameter_row(state, i);
		tg_box_pack(GTK_BOX(group_box), row, FALSE, FALSE, 0);
		if(rows) rows[n] = row;
		n++;
	}
	return n;
}

static GtkWidget *create_group_box(void)
{
	GtkWidget *group_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
	tg_set_margin(group_box, 4);
	return group_box;
}

/* A foldable group, open. Returns it. */
static GtkWidget *add_group_frame(GtkWidget *box, GtkWidget *group_box, int group)
{
	static const char *groups[] = {N_("Signal conditioning"), N_("Noise suppression"),
		N_("Period detection"), N_("Automatic BPH"), N_("Beat separation"),
		N_("Waveform folding"), N_("Trace tracking"), N_("Amplitude detection"),
		N_("Calibration service details")};
	GtkWidget *frame = gtk_expander_new(_(groups[group]));
	gtk_expander_set_expanded(GTK_EXPANDER(frame), TRUE);
	tg_container_add(frame, group_box);
	tg_box_pack(GTK_BOX(box), frame, FALSE, FALSE, 0);
	return frame;
}

/* A group of the Advanced page: its advanced parameters, then the expert
 * ones. A group with only expert parameters is hidden whole. */
static void add_parameter_group(struct algorithm_dialog *state, GtkWidget *box, int group)
{
	GtkWidget *group_box = create_group_box();
	if(group == GROUP_NOISE) {
		state->light_notice = help_label(_(
			"When Light mode is applied, these settings are inactive; their values are retained."));
		tg_box_pack(GTK_BOX(group_box), state->light_notice, FALSE, FALSE, 0);
		g_signal_connect_object(state->light, "toggled", G_CALLBACK(set_light_notice),
			state->light_notice, 0);
	}
	GtkWidget *expert_rows[ALG_COUNT];
	int n_advanced = add_parameter_rows(state, group_box, group, 0, NULL);
	int n_expert = add_parameter_rows(state, group_box, group, 1, expert_rows);
	GtkWidget *frame = add_group_frame(box, group_box, group);
	if(!n_advanced) {
		g_ptr_array_add(state->expert_items, frame);
		return;
	}
	for(int i = 0; i < n_expert; i++)
		g_ptr_array_add(state->expert_items, expert_rows[i]);
}

/* A page that scrolls. Returns the box of its contents. */
static GtkWidget *add_scrolled_page(GtkWidget *tabs, const char *title)
{
	GtkWidget *scroll = gtk_scrolled_window_new();
	gtk_scrolled_window_set_policy(
		GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
	tg_set_margin(box, 8);
	tg_container_add(scroll, box);
	gtk_notebook_append_page(GTK_NOTEBOOK(tabs), scroll, gtk_label_new(title));
	return box;
}

/* The Advanced page. Returns the button that shows the expert parameters. */
static GtkWidget *add_advanced_page(struct algorithm_dialog *state, GtkWidget *tabs)
{
	GtkWidget *box = add_scrolled_page(tabs, _("Advanced"));
	GtkWidget *expert = gtk_check_button_new_with_label(_("Show Expert settings"));
	tg_box_pack(GTK_BOX(box), expert, FALSE, FALSE, 0);
	for(int group = 0; group < GROUP_COUNT; group++)
		if(group != GROUP_CALIBRATION) add_parameter_group(state, box, group);
	return expert;
}

static void add_calibration_page(struct algorithm_dialog *state, GtkWidget *tabs)
{
	GtkWidget *box = add_scrolled_page(tabs, _("Calibration"));
	state->calibration_expert =
		gtk_check_button_new_with_label(_("Edit calibration settings (Expert)"));
	tg_box_pack(GTK_BOX(box), state->calibration_expert, FALSE, FALSE, 0);
	GtkWidget *group_box = create_group_box();
	for(int i = ALG_CAL_COUNT; i < ALG_COUNT; i++)
		tg_box_pack(
			GTK_BOX(group_box), create_parameter_row(state, i), FALSE, FALSE, 0);
	add_group_frame(box, group_box, GROUP_CALIBRATION);
}

/* The warning, the pages and the legend. Returns the notebook of the pages. */
static GtkWidget *add_dialog_contents(GtkWidget *dialog)
{
	GtkWidget *content = gtk_dialog_get_content_area(GTK_DIALOG(dialog));
	GtkWidget *warning = gtk_label_new(_(
		"Warning: changing Advanced or Expert parameters can produce incorrect measurements. Applying changes restarts the measurement and clears the live Trend."));
	gtk_label_set_wrap(GTK_LABEL(warning), TRUE);
	tg_box_pack(GTK_BOX(content), warning, FALSE, FALSE, 8);
	GtkWidget *tabs = gtk_notebook_new();
	tg_box_pack(GTK_BOX(content), tabs, TRUE, TRUE, 0);
	GtkWidget *legend = gtk_label_new(_("Highlighted parameters differ from their defaults."));
	tg_box_pack(GTK_BOX(content), legend, FALSE, FALSE, 8);
	return tabs;
}

/* The real-time tab is shown while the dialog is open: it is the one with
 * the diagnostics */
static void select_live_tab(struct algorithm_dialog *state)
{
	struct main_window *w = state->window;
	int current = gtk_notebook_get_current_page(GTK_NOTEBOOK(w->notebook));
	GtkWidget *previous = gtk_notebook_get_nth_page(GTK_NOTEBOOK(w->notebook), current);
	if(previous) state->previous_tab = g_object_ref(previous);
	algorithm_dialog_state_changed(w);
	gtk_notebook_set_current_page(GTK_NOTEBOOK(w->notebook),
		gtk_notebook_page_num(GTK_NOTEBOOK(w->notebook), w->active_panel->panel));
}

void algorithm_settings_open(struct main_window *w)
{
	if(w->algorithm_dialog) {
		gtk_window_present(GTK_WINDOW(w->algorithm_dialog));
		return;
	}
	GtkWidget *dialog = gtk_dialog_new_with_buttons(_("Algorithm configuration"),
		GTK_WINDOW(w->window), GTK_DIALOG_DESTROY_WITH_PARENT, _("Cancel"),
		GTK_RESPONSE_CANCEL, _("Reset to defaults"), RESPONSE_RESET, _("Apply"),
		GTK_RESPONSE_APPLY, _("Save"), GTK_RESPONSE_OK, NULL);
	gtk_window_set_default_size(GTK_WINDOW(dialog), 520, 620);
	struct algorithm_dialog *state = g_new0(struct algorithm_dialog, 1);
	state->window = w;
	g_object_set_data_full(G_OBJECT(dialog), "algorithm-dialog-state", state, g_free);
	state->expert_items = g_ptr_array_new();
	g_object_set_data_full(G_OBJECT(dialog), "expert-items", state->expert_items,
		(GDestroyNotify)g_ptr_array_unref);
	w->algorithm_dialog = dialog;
	select_live_tab(state);

	GtkWidget *tabs = add_dialog_contents(dialog);
	add_basic_page(state, tabs);
	GtkWidget *expert = add_advanced_page(state, tabs);
	add_calibration_page(state, tabs);
	tg_show_all(dialog);

	// Filling the pages is not editing
	for(int i = ALG_CAL_COUNT; i < ALG_COUNT; i++)
		g_object_set_data(G_OBJECT(state->spins[i]), "calibration-edited", NULL);
	g_signal_connect(
		expert, "toggled", G_CALLBACK(set_expert_visibility), state->expert_items);
	set_expert_visibility(expert, state->expert_items);
	set_light_notice(state->light, state->light_notice);
	g_signal_connect(state->calibration_expert, "toggled",
		G_CALLBACK(set_calibration_editable), state->spins);
	set_calibration_editable(state->calibration_expert, state->spins);
	g_signal_connect(dialog, "response", G_CALLBACK(algorithm_dialog_response), state);
	g_signal_connect(dialog, "destroy", G_CALLBACK(algorithm_dialog_destroy), state);
}
