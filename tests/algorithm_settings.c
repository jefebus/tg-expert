#include <assert.h>

#include "../src/core/algorithm_settings.c"
#include "../src/ui/algorithm_dialog.c"

/* The names the settings table and its functions had before they were shared */
#define parameters algorithm_parameter_info
#define sample_windows_valid algorithm_windows_valid
#define set_algorithm_values algorithm_settings_set_values

static int errors;
static int dialog_changes;

void error(char *format, ...)
{
	UNUSED(format);
	errors++;
}

void request_algorithm_restart(struct main_window *w, int light)
{
	UNUSED(w);
	UNUSED(light);
}

void algorithm_dialog_state_changed(struct main_window *w)
{
	UNUSED(w);
	dialog_changes++;
}

int main(int argc, char **argv)
{
	UNUSED(argc);
	UNUSED(argv);
	gtk_init();
	struct main_window w = {0};
	w.config_file = g_key_file_new();
	g_key_file_set_double(w.config_file, "algorithm", "taper", 125);
	g_key_file_set_double(w.config_file, "algorithm", "cal_count", 500);
	g_key_file_set_double(w.config_file, "algorithm", "amp_step", 1);
	g_key_file_set_double(w.config_file, "algorithm", "amp_smoothing", 1.5);
	g_key_file_set_double(w.config_file, "algorithm", "amp_smooth_strength", 40);
	g_key_file_set_double(w.config_file, "algorithm", "amp_fall_threshold", 25);
	algorithm_settings_load(&w);
	assert(errors == 1);
	assert(algorithm_parameters[ALG_TAPER] == 125);
	assert(algorithm_parameters[ALG_CAL_COUNT] == 500);
	assert(algorithm_parameters[ALG_AMP_STEP] == parameters[ALG_AMP_STEP].initial);
	assert(algorithm_parameters[ALG_AMP_SMOOTH] == 1.5);
	assert(algorithm_parameters[ALG_AMP_SMOOTH_STRENGTH] == 40);
	assert(algorithm_parameters[ALG_AMP_FALL_THRESHOLD] == 25);
	assert(sample_windows_valid(algorithm_parameters));

	double values[ALG_COUNT];
	memcpy(values, algorithm_parameters, sizeof(values));
	values[ALG_NOISE_SEGMENT] = 2000;
	assert(!sample_windows_valid(values));
	memcpy(values, algorithm_parameters, sizeof(values));
	values[ALG_TIC_SMOOTH] = 50;
	assert(!sample_windows_valid(values));
	memcpy(values, algorithm_parameters, sizeof(values));
	values[ALG_CAL_LOCK_LOW] = 60;
	values[ALG_CAL_LOCK_HIGH] = 55;
	assert(!sample_windows_valid(values));

	for(int i = 0; i < ALG_COUNT; i++)
		values[i] = parameters[i].initial;
	gboolean calibration_edits[ALG_COUNT] = {0};
	values[ALG_AMP_MIN] = 120;
	values[ALG_AMP_SMOOTH] = 1.5;
	values[ALG_AMP_SMOOTH_STRENGTH] = 0;
	values[ALG_AMP_FALL_THRESHOLD] = 30;
	values[ALG_CAL_COUNT] = 500;
	values[ALG_CAL_INTERVAL] = 1.1;
	calibration_edits[ALG_CAL_INTERVAL] = TRUE;
	g_key_file_set_double(w.config_file, "algorithm", "filter", parameters[ALG_FILTER].initial);
	g_key_file_set_double(
		w.config_file, "algorithm", "cal_edge", parameters[ALG_CAL_EDGE].initial);
	g_key_file_set_string(w.config_file, "algorithm", "future_setting", "keep");
	set_algorithm_values(w.config_file, values, calibration_edits);
	assert(!g_key_file_has_key(w.config_file, "algorithm", "filter", NULL));
	assert(!g_key_file_has_key(w.config_file, "algorithm", "cal_edge", NULL));
	assert(g_key_file_get_double(w.config_file, "algorithm", "amp_min", NULL) == 120);
	assert(g_key_file_get_double(w.config_file, "algorithm", "amp_smoothing", NULL) == 1.5);
	assert(g_key_file_get_double(w.config_file, "algorithm", "amp_smooth_strength", NULL) == 0);
	assert(g_key_file_get_double(w.config_file, "algorithm", "amp_fall_threshold", NULL) == 30);
	assert(g_key_file_get_double(w.config_file, "algorithm", "cal_count", NULL) == 500);
	assert(g_key_file_get_double(w.config_file, "algorithm", "cal_interval", NULL) == 1.1);
	assert(g_key_file_get_double(w.config_file, "algorithm", "taper", NULL) == 125);
	assert(g_key_file_get_double(w.config_file, "algorithm", "amp_step", NULL) == 1);
	assert(g_key_file_has_key(w.config_file, "algorithm", "future_setting", NULL));
	values[ALG_CAL_COUNT] = 600;
	set_algorithm_values(w.config_file, values, calibration_edits);
	assert(g_key_file_get_double(w.config_file, "algorithm", "cal_count", NULL) == 500);
	calibration_edits[ALG_CAL_COUNT] = TRUE;
	set_algorithm_values(w.config_file, values, calibration_edits);
	assert(g_key_file_get_double(w.config_file, "algorithm", "cal_count", NULL) == 600);
	algorithm_settings_load(&w);
	assert(algorithm_parameters[ALG_CAL_COUNT] == 600);
	assert(algorithm_parameters[ALG_CAL_INTERVAL] == 1.1);
	assert(algorithm_parameters[ALG_AMP_SMOOTH] == 1.5);
	assert(algorithm_parameters[ALG_AMP_SMOOTH_STRENGTH] == 0);
	assert(algorithm_parameters[ALG_AMP_FALL_THRESHOLD] == 30);
	g_key_file_set_string(w.config_file, "algorithm", "cal_edge", "invalid");
	values[ALG_AMP_MIN] = parameters[ALG_AMP_MIN].initial;
	values[ALG_AMP_SMOOTH] = parameters[ALG_AMP_SMOOTH].initial;
	values[ALG_AMP_SMOOTH_STRENGTH] = parameters[ALG_AMP_SMOOTH_STRENGTH].initial;
	values[ALG_AMP_FALL_THRESHOLD] = parameters[ALG_AMP_FALL_THRESHOLD].initial;
	values[ALG_CAL_INTERVAL] = parameters[ALG_CAL_INTERVAL].initial;
	values[ALG_CAL_COUNT] = parameters[ALG_CAL_COUNT].initial;
	set_algorithm_values(w.config_file, values, calibration_edits);
	assert(!g_key_file_has_key(w.config_file, "algorithm", "amp_min", NULL));
	assert(!g_key_file_has_key(w.config_file, "algorithm", "amp_smoothing", NULL));
	assert(!g_key_file_has_key(w.config_file, "algorithm", "amp_smooth_strength", NULL));
	assert(!g_key_file_has_key(w.config_file, "algorithm", "amp_fall_threshold", NULL));
	assert(!g_key_file_has_key(w.config_file, "algorithm", "cal_interval", NULL));
	assert(!g_key_file_has_key(w.config_file, "algorithm", "cal_count", NULL));
	gchar *invalid_edge = g_key_file_get_string(w.config_file, "algorithm", "cal_edge", NULL);
	assert(!strcmp(invalid_edge, "invalid"));
	g_free(invalid_edge);

	g_key_file_remove_key(w.config_file, "algorithm", "cal_edge", NULL);
	g_key_file_remove_key(w.config_file, "algorithm", "amp_step", NULL);
	g_key_file_set_double(w.config_file, "algorithm", "amp_smooth_strength", 101);
	int previous_errors = errors;
	algorithm_settings_load(&w);
	assert(errors == previous_errors + 1);
	assert(algorithm_parameters[ALG_AMP_SMOOTH_STRENGTH] ==
		parameters[ALG_AMP_SMOOTH_STRENGTH].initial);

	g_key_file_set_comment(w.config_file, "algorithm", "taper", "Keep this comment", NULL);
	gchar *before = g_key_file_to_data(w.config_file, NULL, NULL);
	GtkWidget *spins[ALG_COUNT] = {0};
	w.config_file_name = "";
	assert(!save_algorithm_settings(&w, spins, 0));
	gchar *after = g_key_file_to_data(w.config_file, NULL, NULL);
	assert(!strcmp(before, after));
	g_free(before);
	g_free(after);
	struct output_panel panel = {0};
	w.window = gtk_window_new();
	w.notebook = gtk_notebook_new();
	gtk_window_set_child(GTK_WINDOW(w.window), w.notebook);
	panel.panel = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	w.active_panel = &panel;
	GtkWidget *other = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_notebook_append_page(GTK_NOTEBOOK(w.notebook), panel.panel, gtk_label_new("Live"));
	gtk_notebook_append_page(GTK_NOTEBOOK(w.notebook), other, gtk_label_new("Saved"));
	gtk_widget_set_visible(w.window, TRUE);
	gtk_notebook_set_current_page(GTK_NOTEBOOK(w.notebook), 1);
	algorithm_settings_open(&w);
	assert(w.algorithm_dialog && dialog_changes == 1);
	assert(gtk_notebook_get_current_page(GTK_NOTEBOOK(w.notebook)) == 0);
	GtkWidget *dialog = w.algorithm_dialog;
	algorithm_settings_open(&w);
	assert(w.algorithm_dialog == dialog && dialog_changes == 1);
	struct algorithm_dialog *state =
		g_object_get_data(G_OBJECT(dialog), "algorithm-dialog-state");
	assert(gtk_widget_get_has_tooltip(state->spins[ALG_AMP_SMOOTH]));
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(state->spins[ALG_AMP_MIN]), 120);
	gtk_dialog_response(GTK_DIALOG(dialog), RESPONSE_RESET);
	assert(gtk_spin_button_get_value(GTK_SPIN_BUTTON(state->spins[ALG_AMP_MIN])) ==
		parameters[ALG_AMP_MIN].initial);
	gtk_dialog_response(GTK_DIALOG(dialog), GTK_RESPONSE_CANCEL);
	assert(!w.algorithm_dialog && dialog_changes == 2);
	assert(gtk_notebook_get_current_page(GTK_NOTEBOOK(w.notebook)) == 1);
	algorithm_settings_open(&w);
	assert(w.algorithm_dialog && dialog_changes == 3);
	gtk_window_destroy(GTK_WINDOW(w.window));
	assert(!w.algorithm_dialog && dialog_changes == 4);
	g_key_file_free(w.config_file);
	return 0;
}
