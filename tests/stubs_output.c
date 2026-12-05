/* The two combo boxes of output_panel.c that correlations.c calls, for test
 * programs linked without the output panel. Not for tests that include
 * output_panel.c (detection_status): they would define them twice. */
#include "../src/tg.h"

GtkWidget *op_create_trend_span_combo(struct output_panel *op)
{
	UNUSED(op);
	return NULL;
}

GtkWidget *op_create_trend_be_combo(struct output_panel *op)
{
	UNUSED(op);
	return NULL;
}
