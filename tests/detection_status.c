#include <assert.h>
#include <string.h>

#include "../src/tg.h"
static char drawn_text[1024];
static void capture_text(cairo_t *cr, const char *text);
#define cairo_show_text capture_text
#include "../src/ui/output_panel.c"
#undef cairo_show_text

#ifdef DEBUG
int testing;

void print_debug(char *format, ...)
{
	UNUSED(format);
}
#endif

static void capture_text(cairo_t *cr, const char *text)
{
	assert(strlen(drawn_text) + strlen(text) < sizeof(drawn_text));
	strcat(drawn_text, text);
	cairo_show_text(cr, text);
}

static int visible_switcher_buttons(GtkWidget *switcher)
{
	GList *children = gtk_container_get_children(GTK_CONTAINER(switcher));
	int visible = 0;
	for(GList *child = children; child; child = child->next)
		if(gtk_widget_get_visible(GTK_WIDGET(child->data))) visible++;
	g_list_free(children);
	return visible;
}

int main(int argc, char **argv)
{
	gtk_init(&argc, &argv);
	assert(detection_status_message(DETECTION_STATUS_OK) == NULL);
#ifdef DEBUG
	const char *messages[] = {"No watch detected: no valid beat period found.",
		"No watch detected: the detected period is too long.",
		"No watch detected: tic and toc could not be separated.",
		"No watch detected: the beat period is too unstable.",
		"Rate only: tic and toc could not be separated; beat error and amplitude are unavailable.",
		"Amplitude unavailable: lift pulses could not be measured.",
		"Amplitude unavailable: the measured amplitude is too low.",
		"Amplitude unavailable: the measured amplitude is too high.",
		"Amplitude unavailable: tic and toc amplitudes differ too much."};
#endif
	for(int i = DETECTION_STATUS_NO_WAVEFORM; i <= DETECTION_STATUS_AMPLITUDE_INCONSISTENT;
		i++) {
#ifdef DEBUG
		assert(!strcmp(
			detection_status_message(i), messages[i - DETECTION_STATUS_NO_WAVEFORM]));
#else
		assert(!strcmp(detection_status_message(i),
			i >= DETECTION_STATUS_AMPLITUDE_NOT_FOUND ? "Amplitude unavailable."
				: i == DETECTION_STATUS_RATE_ONLY
				? "Rate only: beat error and amplitude unavailable."
				: "No watch detected."));
#endif
	}
	struct snapshot snapshot = {0};
	struct output_panel panel = {0};
	panel.snst = &snapshot;
	/* No container owns the label: take its floating reference, and give it back at the
	 * end (gtk_widget_destroy() alone does not free a widget without a parent) */
	panel.detection_status_label = g_object_ref_sink(gtk_label_new(""));
	gtk_widget_show(panel.detection_status_label);

	snapshot.detection_status = DETECTION_STATUS_NO_WAVEFORM;
	gint64 before = g_get_monotonic_time();
	update_detection_status(&panel);
	assert(gtk_widget_get_visible(panel.detection_status_label));
	gint64 first_deadline = panel.detection_status_until;
	assert(first_deadline >= before + 2000000);

	snapshot.detection_status = DETECTION_STATUS_AMPLITUDE_TOO_HIGH;
	update_detection_status(&panel);
	assert(panel.shown_detection_status == DETECTION_STATUS_NO_WAVEFORM);
	assert(panel.detection_status_until == first_deadline);

	snapshot.detection_status = DETECTION_STATUS_AMPLITUDE_TOO_LOW;
	panel.detection_status_until = g_get_monotonic_time() - 1;
	update_detection_status(&panel);
#ifdef DEBUG
	assert(panel.shown_detection_status == DETECTION_STATUS_AMPLITUDE_TOO_LOW);
	assert(!strcmp(gtk_label_get_text(GTK_LABEL(panel.detection_status_label)),
		"Amplitude unavailable: the measured amplitude is too low."));
#else
	assert(panel.shown_detection_status == DETECTION_STATUS_AMPLITUDE_NOT_FOUND);
	assert(!strcmp(gtk_label_get_text(GTK_LABEL(panel.detection_status_label)),
		"Amplitude unavailable."));
	gint64 amplitude_deadline = panel.detection_status_until;
	snapshot.detection_status = DETECTION_STATUS_AMPLITUDE_INCONSISTENT;
	update_detection_status(&panel);
	assert(panel.detection_status_until == amplitude_deadline);
#endif

	snapshot.detection_status = DETECTION_STATUS_OK;
	panel.detection_status_until = g_get_monotonic_time() + 2000000;
	update_detection_status(&panel);
	assert(gtk_widget_get_visible(panel.detection_status_label));
	panel.detection_status_until = g_get_monotonic_time() - 1;
	update_detection_status(&panel);
	assert(gtk_widget_get_visible(panel.detection_status_label));
	assert(!strcmp(gtk_label_get_text(GTK_LABEL(panel.detection_status_label)), " "));
	assert(!gtk_widget_get_has_tooltip(panel.detection_status_label));
	gtk_widget_destroy(panel.detection_status_label);
	g_object_unref(panel.detection_status_label);

	struct processing_buffers buffers = {0};
	snapshot.pb = &buffers;
	snapshot.rate_only = 1;
	snapshot.rate = 23;
	snapshot.amp = 230;
	snapshot.be = 1.5;
	snapshot.la = 52;
	snapshot.guessed_bph = 21600;
	cairo_surface_t *surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 800, 100);
	cairo_t *cr = cairo_create(surface);
	draw_results_table(cr, 0, 800, 100, &snapshot, &buffers, 0);
	assert(strstr(drawn_text, "+23s/d------52"));
	cairo_destroy(cr);
	cairo_surface_destroy(surface);

	struct snapshot *saved = calloc(1, sizeof(*saved));
	struct output_panel *saved_panel = init_output_panel(NULL, saved, 0);
	assert(gtk_widget_get_visible(saved_panel->detection_status_label));
	assert(!strcmp(gtk_label_get_text(GTK_LABEL(saved_panel->detection_status_label)), " "));
	int empty_min, empty_natural, message_min, message_natural;
	gtk_widget_get_preferred_height_for_width(
		saved_panel->detection_status_label, 120, &empty_min, &empty_natural);
	saved->rate_only = 1;
	saved->detection_status = DETECTION_STATUS_RATE_ONLY;
	update_detection_status(saved_panel);
	assert(!strcmp(gtk_label_get_text(GTK_LABEL(saved_panel->detection_status_label)),
		detection_status_message(DETECTION_STATUS_RATE_ONLY)));
	gtk_widget_get_preferred_height_for_width(
		saved_panel->detection_status_label, 120, &message_min, &message_natural);
	assert(empty_min > 0 && empty_min == message_min && empty_natural == message_natural);
	assert(gtk_widget_get_has_tooltip(saved_panel->detection_status_label));
	char *tooltip = gtk_widget_get_tooltip_text(saved_panel->detection_status_label);
	assert(!strcmp(tooltip, detection_status_message(DETECTION_STATUS_RATE_ONLY)));
	g_free(tooltip);
	gtk_widget_show_all(saved_panel->panel);
	assert(gtk_widget_get_visible(saved_panel->detection_status_label));
	GtkWidget *calibration =
		gtk_stack_get_child_by_name(GTK_STACK(saved_panel->right_stack), "calibration");
	assert(!gtk_widget_get_visible(calibration));
	assert(gtk_widget_get_visible(saved_panel->right_switcher));
	assert(visible_switcher_buttons(saved_panel->right_switcher) == 3);
	saved->calibrate = 1;
	update_right_side(saved_panel);
	assert(gtk_widget_get_visible(calibration));
	assert(!gtk_widget_get_visible(saved_panel->right_switcher));
	assert(!strcmp(gtk_stack_get_visible_child_name(GTK_STACK(saved_panel->right_stack)),
		"calibration"));
	gtk_widget_show_all(saved_panel->panel);
	assert(!gtk_widget_get_visible(saved_panel->right_switcher));
	saved->calibrate = 0;
	update_right_side(saved_panel);
	assert(!gtk_widget_get_visible(calibration));
	assert(gtk_widget_get_visible(saved_panel->right_switcher));
	assert(!strcmp(
		gtk_stack_get_visible_child_name(GTK_STACK(saved_panel->right_stack)), "panels"));
	gtk_widget_show_all(saved_panel->panel);
	assert(!gtk_widget_get_visible(calibration));
	assert(visible_switcher_buttons(saved_panel->right_switcher) == 3);
	saved->detection_status = DETECTION_STATUS_OK;
	saved_panel->detection_status_until = g_get_monotonic_time() - 1;
	update_detection_status(saved_panel);
	gtk_widget_get_preferred_height_for_width(
		saved_panel->detection_status_label, 120, &message_min, &message_natural);
	assert(empty_min == message_min && empty_natural == message_natural);
	gtk_widget_destroy(saved_panel->panel);
	op_destroy(saved_panel);

	saved = calloc(1, sizeof(*saved));
	saved->rate_only = 1;
	saved->detection_status = DETECTION_STATUS_RATE_ONLY;
	saved_panel = init_output_panel(NULL, saved, 0);
	assert(!strcmp(gtk_label_get_text(GTK_LABEL(saved_panel->detection_status_label)),
		detection_status_message(DETECTION_STATUS_RATE_ONLY)));
	gtk_widget_destroy(saved_panel->panel);
	op_destroy(saved_panel);

	struct computer computer = {0};
	saved = calloc(1, sizeof(*saved));
	saved->pb = calloc(1, sizeof(*saved->pb));
	saved->pb->sample_rate = 100;
	saved->pb->sample_count = 100;
	saved->pb->period = 100;
	saved->pb->waveform = calloc(100, sizeof(float));
	saved->sample_rate = saved->nominal_sr = 100;
	saved->guessed_bph = 21600;
	saved->la = 52;
	struct algorithm_trace *trace =
		calloc(1, sizeof(*trace) + (TRACE_STAGE_COUNT * 100 + 100) * sizeof(float));
	trace->count = trace->sample_rate = 100;
	trace->tic_valid = 1;
	trace->tic_index = 85;
	trace->peak = 10;
	algorithm_trace_stage(trace, TRACE_RAW)[85] = 1;
	algorithm_trace_stage(trace, TRACE_HIGHPASS)[89] = 10;
	saved->pb->trace = trace;
	saved_panel = init_output_panel(&computer, saved, 0);
	assert(gtk_widget_get_ancestor(saved_panel->debug_layers[TRACE_RAW], GTK_TYPE_POPOVER));
	assert(gtk_toggle_button_get_active(
		GTK_TOGGLE_BUTTON(saved_panel->debug_layers[TRACE_RAW])));
	GtkWidget *diagnostic =
		gtk_stack_get_child_by_name(GTK_STACK(saved_panel->right_stack), "algorithm-debug");
	assert(!gtk_widget_get_visible(diagnostic));
	gtk_widget_show_all(saved_panel->panel);
	assert(!gtk_widget_get_visible(diagnostic));
	gtk_stack_set_visible_child_name(GTK_STACK(saved_panel->right_stack), "trend");
	op_set_algorithm_diagnostics(saved_panel, 1);
	assert(gtk_widget_get_visible(diagnostic));
	assert(!gtk_widget_get_visible(saved_panel->right_switcher));
	assert(!strcmp(gtk_stack_get_visible_child_name(GTK_STACK(saved_panel->right_stack)),
		"algorithm-debug"));
	GtkAllocation allocation = {0, 0, 800, 180};
	gtk_widget_size_allocate(saved_panel->debug_signal_area, &allocation);
	cairo_surface_t *with_raw = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 800, 180);
	cairo_t *with_cr = cairo_create(with_raw);
	drawn_text[0] = 0;
	debug_signal_draw(GTK_DRAWING_AREA(saved_panel->debug_signal_area), with_cr,
		gtk_widget_get_allocated_width(saved_panel->debug_signal_area),
		gtk_widget_get_allocated_height(saved_panel->debug_signal_area), saved_panel);
	assert(strstr(drawn_text, "Noise suppression is inactive"));
	assert(strstr(drawn_text, "Time relative to tic"));
	cairo_destroy(with_cr);
	cairo_surface_flush(with_raw);

	algorithm_trace_stage(trace, TRACE_RAW)[85] = 0;
	algorithm_trace_stage(trace, TRACE_RAW)[65] = 1;
	algorithm_trace_stage(trace, TRACE_HIGHPASS)[89] = 0;
	algorithm_trace_stage(trace, TRACE_HIGHPASS)[69] = 10;
	trace->tic_index = 65;
	cairo_surface_t *shifted = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 800, 180);
	cairo_t *shifted_cr = cairo_create(shifted);
	drawn_text[0] = 0;
	debug_signal_draw(GTK_DRAWING_AREA(saved_panel->debug_signal_area), shifted_cr,
		gtk_widget_get_allocated_width(saved_panel->debug_signal_area),
		gtk_widget_get_allocated_height(saved_panel->debug_signal_area), saved_panel);
	cairo_destroy(shifted_cr);
	cairo_surface_flush(shifted);
	int stride = cairo_image_surface_get_stride(with_raw);
	assert(!memcmp(cairo_image_surface_get_data(with_raw),
		cairo_image_surface_get_data(shifted), stride * 180));
	gtk_toggle_button_set_active(
		GTK_TOGGLE_BUTTON(saved_panel->debug_layers[TRACE_HIGHPASS]), TRUE);
	cairo_surface_t *more_layers = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 800, 180);
	cairo_t *more_cr = cairo_create(more_layers);
	drawn_text[0] = 0;
	debug_signal_draw(GTK_DRAWING_AREA(saved_panel->debug_signal_area), more_cr,
		gtk_widget_get_allocated_width(saved_panel->debug_signal_area),
		gtk_widget_get_allocated_height(saved_panel->debug_signal_area), saved_panel);
	cairo_destroy(more_cr);
	cairo_surface_flush(more_layers);
	assert(memcmp(cairo_image_surface_get_data(shifted),
		cairo_image_surface_get_data(more_layers), stride * 180));
	assert(!memcmp(cairo_image_surface_get_data(shifted) + 85 * stride + 620 * 4,
		cairo_image_surface_get_data(more_layers) + 85 * stride + 620 * 4, 4));
	cairo_surface_destroy(shifted);
	cairo_surface_destroy(more_layers);
	gtk_toggle_button_set_active(
		GTK_TOGGLE_BUTTON(saved_panel->debug_layers[TRACE_HIGHPASS]), FALSE);
	gtk_toggle_button_set_active(
		GTK_TOGGLE_BUTTON(saved_panel->debug_layers[TRACE_RAW]), FALSE);
	cairo_surface_t *without_raw = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 800, 180);
	cairo_t *without_cr = cairo_create(without_raw);
	drawn_text[0] = 0;
	debug_signal_draw(GTK_DRAWING_AREA(saved_panel->debug_signal_area), without_cr,
		gtk_widget_get_allocated_width(saved_panel->debug_signal_area),
		gtk_widget_get_allocated_height(saved_panel->debug_signal_area), saved_panel);
	cairo_destroy(without_cr);
	cairo_surface_flush(without_raw);
	assert(memcmp(cairo_image_surface_get_data(with_raw),
		cairo_image_surface_get_data(without_raw),
		cairo_image_surface_get_stride(with_raw) * 180));
	cairo_surface_destroy(with_raw);
	cairo_surface_destroy(without_raw);
	op_set_algorithm_diagnostics(saved_panel, 0);
	assert(!gtk_widget_get_visible(diagnostic));
	assert(gtk_widget_get_visible(saved_panel->right_switcher));
	assert(!strcmp(
		gtk_stack_get_visible_child_name(GTK_STACK(saved_panel->right_stack)), "trend"));
	gtk_widget_destroy(saved_panel->panel);
	op_destroy(saved_panel);
	return 0;
}
