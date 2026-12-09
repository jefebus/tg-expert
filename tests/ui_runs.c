/* Runs and snapshots in their tabs, and the saved watches, used as a person would (see
 * ui_harness.h): Record, Pause and Stop, names and positions, deleting (TG-35), correcting the watch
 * or the lift angle, and saving, choosing and deleting a watch. */
#include "ui_harness.h"

static GtkWidget *tab(struct main_window *w, int i)
{
	return gtk_notebook_get_nth_page(GTK_NOTEBOOK(w->notebook), i);
}

static void check_titles(struct main_window *w, const char *const *titles, int line)
{
	int n = 0;
	for(; titles[n]; n++)
		if(n + 1 >= ui_tabs(w) || strcmp(ui_tab_title(w, n + 1), titles[n])) {
			fprintf(stderr, "line %d: tab %d is not \"%s\" but \"%s\"\n", line, n + 1, titles[n],
				n + 1 < ui_tabs(w) ? ui_tab_title(w, n + 1) : "(none)");
			exit(1);
		}
	if(ui_tabs(w) != n + 1) {
		fprintf(stderr, "line %d: %d tabs, not %d\n", line, ui_tabs(w), n + 1);
		exit(1);
	}
}

/* The titles of all the tabs after the real-time one */
#define CHECK_TABS(W, ...) check_titles((W), (const char *const[]){__VA_ARGS__, NULL}, __LINE__)

static void set_position(struct main_window *w, int position)
{
	gtk_combo_box_set_active(GTK_COMBO_BOX(w->snapshot_position_combo), position);
}

static void set_name(struct main_window *w, const char *name)
{
	gtk_editable_set_text(GTK_EDITABLE(w->snapshot_name_entry), name);
}

/* A shortcut: the action of the window it is given to, if any, is activated */
static gboolean press(struct main_window *w, guint key, guint modifiers)
{
	char *accel = gtk_accelerator_name(key, modifiers);
	char **actions = gtk_application_get_actions_for_accel(
		gtk_window_get_application(GTK_WINDOW(w->window)), accel);
	gboolean handled = FALSE;
	if(actions[0] && g_str_has_prefix(actions[0], "win.")) {
		g_action_group_activate_action(G_ACTION_GROUP(w->window), actions[0] + 4, NULL);
		handled = TRUE;
	}
	g_strfreev(actions);
	g_free(accel);
	ui_settle();
	return handled;
}

/* ---- Record, Pause, Stop and snapshots ---- */

static void test_runs(struct main_window *w)
{
	/* Nothing measured: nothing to keep, and nothing to take a snapshot of */
	CHECK(w->recording && w->run_number == 1);
	CHECK(press(w, GDK_KEY_space, GDK_CONTROL_MASK));
	ui_click(w->stop_button);
	CHECK(!w->recording && ui_tabs(w) == 1);
	CHECK(!strcmp(ui_button_text(w->record_button), "Record"));
	CHECK_TEXT(gtk_label_get_text(GTK_LABEL(w->live_tab_label)), "stopped");
	CHECK(!gtk_widget_get_sensitive(w->stop_button));
	ui_menu(w, "New session");
	CHECK(w->recording && w->run_number == 1);
	ui_signal(w);
	CHECK(!strcmp(ui_button_text(w->record_button), "Pause"));

	/* Snapshots do not stop the run; Ctrl+Space takes one as well */
	ui_readings(w, 5, 1, 280);
	set_position(w, POS_DU);
	ui_click(w->snapshot_button);
	set_position(w, POS_CR);
	CHECK(press(w, GDK_KEY_space, GDK_CONTROL_MASK));
	CHECK(!press(w, GDK_KEY_space, 0)); // left to the button or field with the focus
	CHECK_TABS(w, "1.2 (CR)", "1.1 (DU)");
	CHECK(w->recording && w->active_panel->trend->count == 5);

	/* Stop closes it into its tab, and Record starts another from zero */
	ui_click(w->stop_button);
	CHECK_TABS(w, "Run 1", "1.2 (CR)", "1.1 (DU)");
	CHECK(w->active_panel->trend->count == 0);
	ui_readings(w, 3, 1, 280);
	CHECK(w->active_panel->trend->count == 0);
	ui_click(w->record_button);
	CHECK(w->run_number == 2);
	CHECK_TEXT(gtk_label_get_text(GTK_LABEL(w->live_tab_label)), "Run 2");
	set_position(w, POS_NONE);
	ui_readings(w, 2, 1, 280);
	ui_click(w->snapshot_button);
	CHECK_TABS(w, "2.1", "Run 1", "1.2 (CR)", "1.1 (DU)");

	/* On the tab of a snapshot: its name and its position, and none of the live controls */
	struct output_panel *snap = ui_select_tab(w, 1);
	CHECK(!snap->trend && !gtk_widget_get_visible(w->record_button));
	CHECK(gtk_widget_get_visible(w->snapshot_name));
	CHECK_SHOWN(w->snapshot_name, "Current snapshot:");
	CHECK(press(w, GDK_KEY_space, GDK_CONTROL_MASK) && ui_tabs(w) == 5);
	set_name(w, "oiled");
	set_position(w, POS_CU);
	CHECK(snap->snst->position == POS_CU && w->live_position == POS_NONE);
	CHECK_TABS(w, "2.1 oiled (CU)", "Run 1", "1.2 (CR)", "1.1 (DU)");
	set_name(w, "  "); // as none
	CHECK_TABS(w, "2.1 (CU)", "Run 1", "1.2 (CR)", "1.1 (DU)");

	/* On that of a run: its name; its positions are those of its Trend */
	struct output_panel *run = ui_select_tab(w, 2);
	CHECK(run->trend->count == 5);
	CHECK_SHOWN(w->snapshot_name, "Current run:");
	CHECK(!gtk_widget_is_sensitive(w->snapshot_position_combo));
	set_name(w, "As received");
	CHECK_TABS(w, "2.1 (CU)", "Run 1 As received", "1.2 (CR)", "1.1 (DU)");
	ui_select_tab(w, 3); // the field shows the name of each tab, and renames none
	CHECK(!strcmp(gtk_editable_get_text(GTK_EDITABLE(w->snapshot_name_entry)), ""));
	ui_select_tab(w, 2);
	CHECK(!strcmp(gtk_editable_get_text(GTK_EDITABLE(w->snapshot_name_entry)), "As received"));

	/* Back to the real-time tab, where the run went on */
	ui_select_tab(w, 0);
	CHECK(gtk_widget_get_visible(w->record_button) && w->recording);
	CHECK(gtk_combo_box_get_active(GTK_COMBO_BOX(w->snapshot_position_combo)) == POS_NONE);
}

/* Pause keeps the run open without readings; Record goes on with it after a
 * new settling time, and only Stop closes it */
static void test_pause(struct main_window *w)
{
	ui_signal(w);
	ui_readings(w, 4, 1, 280);
	CHECK(w->active_panel->trend->count == 4);
	ui_click(w->record_button);
	CHECK(w->recording && w->run_paused && ui_tabs(w) == 1);
	CHECK(!strcmp(ui_button_text(w->record_button), "Record"));
	CHECK(gtk_widget_get_sensitive(w->stop_button));
	CHECK_TEXT(gtk_label_get_text(GTK_LABEL(w->live_tab_label)), "Run 1");
	ui_readings(w, 3, 1, 280);
	CHECK(w->active_panel->trend->count == 4);
	CHECK(!gtk_widget_get_sensitive(w->snapshot_button));

	gtk_spin_button_set_value(GTK_SPIN_BUTTON(w->active_panel->settling_spin), 20);
	ui_click(w->record_button);
	CHECK(w->recording && !w->run_paused && w->run_number == 1);
	CHECK(!strcmp(ui_button_text(w->record_button), "Pause"));
	CHECK(w->active_panel->trend->settling_until_us > 0);
	ui_readings(w, 3, 1, 280);
	CHECK(w->active_panel->trend->count == 7);

	/* Stop also from a pause: one run, with all its readings */
	ui_click(w->record_button);
	ui_click(w->stop_button);
	CHECK(!w->recording && !w->run_paused);
	CHECK_TABS(w, "Run 1");
	CHECK(ui_select_tab(w, 1)->trend->count == 7);
	ui_select_tab(w, 0);
}

/* ---- Marks of events ---- */

/* While the dialog of a mark is open the run is paused */
static void check_paused(GtkWidget *dialog, void *data)
{
	UNUSED(dialog);
	struct main_window *w = data;
	CHECK(w->recording && w->run_paused);
}

/* In the dialog of a mark: Winding, with a text */
static void fill_mark(GtkWidget *dialog, void *data)
{
	tg_toggle_set(ui_button(dialog, "_Winding"), TRUE);
	gtk_editable_set_text(GTK_EDITABLE(ui_nth(dialog, GTK_TYPE_ENTRY, 0)), data);
}

static void test_marks(struct main_window *w)
{
	ui_signal(w);
	ui_readings(w, 10, 1, 280);
	CHECK(gtk_widget_get_sensitive(w->mark_button) && ui_menu_enabled(w, "Mark an event…"));
	CHECK(gtk_widget_get_sensitive(w->active_panel->trend_mark_button));
	/* The kind proposed first is an adjustment. The run is paused while the dialog is
	 * open, and goes on settling when it closes, right after the mark */
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(w->active_panel->settling_spin), 20);
	ui_expect_do("Mark on the Trend", GTK_RESPONSE_ACCEPT, check_paused, w);
	ui_click(w->mark_button);
	struct trend *t = w->active_panel->trend;
	CHECK(t->mark_count == 1 && t->marks[0].kind == TREND_MARK_ADJUST && !t->marks[0].text[0]);
	CHECK(w->recording && !w->run_paused && t->settling_until_us > 0);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(w->active_panel->settling_spin), 0);
	CHECK(session_is_modified(w));
	ui_readings(w, 5, 3, 290);

	// Ctrl+M too; also while paused, where the readings stop
	ui_click(w->record_button);
	ui_expect_do("Mark on the Trend", GTK_RESPONSE_ACCEPT, fill_mark, "full wind");
	CHECK(press(w, GDK_KEY_m, GDK_CONTROL_MASK));
	CHECK(t->mark_count == 2 && t->marks[1].kind == TREND_MARK_WIND);
	CHECK(w->run_paused); // paused by the user: it stays so
	CHECK(!strcmp(t->marks[1].text, "full wind") && t->marks[1].t >= t->marks[0].t);
	CHECK(w->mark_kind == TREND_MARK_WIND); // proposed next time
	// The button of the Trend page and the Edit menu ask the same
	ui_expect("Mark on the Trend", GTK_RESPONSE_CANCEL);
	ui_click(w->active_panel->trend_mark_button);
	ui_expect("Mark on the Trend", GTK_RESPONSE_CANCEL);
	ui_menu(w, "Mark an event…");
	CHECK(t->mark_count == 2);
	ui_click(w->record_button);
	ui_readings(w, 5, 3, 290);

	// The averages since the last mark: the readings after it, at 3 s/d
	struct trend_stats rate, amp, be;
	trend_stats_since(t, trend_last_mark(t)->t, &rate, &amp, &be);
	CHECK(rate.n > 0 && rate.n <= 5 && fabs(trend_stats_mean(&rate) - 3) < 0.5);

	// They go with the run to its tab, and not while stopped
	ui_click(w->stop_button);
	CHECK(!gtk_widget_get_sensitive(w->mark_button) && !ui_menu_enabled(w, "Mark an event…"));
	CHECK(!gtk_widget_get_sensitive(w->active_panel->trend_mark_button));
	struct output_panel *run = ui_select_tab(w, 1);
	CHECK(run->trend->mark_count == 2 && run->trend->marks != t->marks);
	ui_select_tab(w, 0);
}

/* ---- Combining runs ---- */

/* Run 1 in DU and DD, a snapshot, then run 2 with CU measured again: combined, one
 * run with the three positions, the snapshot of run 2 numbered after that of run 1 */
static void test_combine(struct main_window *w)
{
	ui_signal(w);
	CHECK(!ui_menu_enabled(w, "Combine runs…"));
	set_position(w, POS_DU);
	ui_readings(w, 5, 1, 280);
	set_position(w, POS_DD);
	ui_readings(w, 5, 2, 280);
	ui_click(w->snapshot_button);
	ui_click(w->stop_button);
	CHECK(!ui_menu_enabled(w, "Combine runs…")); // one run only
	ui_click(w->record_button);
	set_position(w, POS_CU);
	ui_readings(w, 5, 3, 270);
	ui_click(w->snapshot_button);
	ui_click(w->stop_button);
	CHECK_TABS(w, "Run 2", "2.1 (CU)", "Run 1", "1.1 (DD)");
	CHECK(ui_menu_enabled(w, "Combine runs…"));
	int count1 = ui_select_tab(w, 3)->trend->count;
	int count2 = ui_select_tab(w, 1)->trend->count;

	// The dialog proposes run 2 after run 1; Cancel leaves them as they were
	ui_expect("Combine runs", GTK_RESPONSE_CANCEL);
	ui_menu(w, "Combine runs…");
	CHECK(ui_tabs(w) == 5);
	ui_expect("Combine runs", GTK_RESPONSE_ACCEPT);
	ui_menu(w, "Combine runs…");
	CHECK_TABS(w, "Run 1", "1.2 (CU)", "1.1 (DD)");
	struct output_panel *run = ui_select_tab(w, 1);
	const struct trend *t = run->trend;
	CHECK(t->count == count1 + count2);
	CHECK(t->pos_rate[POS_DU].n && t->pos_rate[POS_DD].n && t->pos_rate[POS_CU].n);
	// Where run 2 starts, marked
	CHECK(t->mark_count == 1 && !strcmp(t->marks[0].text, "Run 2"));
	CHECK(t->samples[count1].t >= t->samples[count1 - 1].t + TREND_INTERVAL_S);
	CHECK(run->snst->saved_state && run->snst->run == 1);
	CHECK(!ui_menu_enabled(w, "Combine runs…") && session_is_modified(w));
	ui_select_tab(w, 0);
}

/* ---- Deleting ---- */

static void test_delete(struct main_window *w)
{
	ui_signal(w);
	CHECK(!g_action_get_enabled(G_ACTION(w->delete_action))); // the run in progress cannot be deleted
	for(int run = 1; run <= 3; run++) {
		ui_readings(w, 2, 1, 280);
		for(int i = 0; i < 3 - run; i++) // run 1 has two snapshots, run 2 has one
			ui_click(w->snapshot_button);
		ui_click(w->stop_button);
		if(run < 3) ui_click(w->record_button);
	}
	CHECK_TABS(w, "Run 3", "Run 2", "2.1", "Run 1", "1.2", "1.1");

	/* The question, from the menu; nothing is deleted without the answer */
	ui_select_tab(w, 4);
	set_name(w, "First");
	ui_expect("Delete the run \"Run 1 First\"?\nIts 2 snapshots are deleted with it.", GTK_RESPONSE_CANCEL);
	ui_menu(w, "Delete run or snapshot…");
	CHECK(ui_tabs(w) == 7);

	/* A snapshot goes alone, with the button next to its name; the others keep their number */
	ui_select_tab(w, 6);
	ui_expect("Delete the snapshot \"1.1\"?", GTK_RESPONSE_ACCEPT);
	ui_click(w->delete_button);
	CHECK_TABS(w, "Run 3", "Run 2", "2.1", "Run 1 First", "1.2");

	/* The close button of a tab, also of one that is not shown */
	ui_select_tab(w, 0);
	ui_expect("Delete the run \"Run 2\"?\nIts snapshot is deleted with it.", GTK_RESPONSE_ACCEPT);
	ui_click(g_object_get_data(G_OBJECT(tab(w, 2)), "tab-close"));
	CHECK_TABS(w, "Run 3", "Run 1 First", "1.2");
	ui_expect("Delete the run \"Run 3\"?\nIt has no snapshots.", GTK_RESPONSE_ACCEPT);
	ui_click(g_object_get_data(G_OBJECT(tab(w, 1)), "tab-close"));
	CHECK_TABS(w, "Run 1 First", "1.2");
	CHECK_DIALOGS_DONE();
	CHECK(session_is_modified(w));

	/* The number of a deleted run is not given again, nor that of a deleted snapshot */
	ui_click(w->record_button);
	CHECK(w->run_number == 4);
	ui_readings(w, 2, 1, 280);
	ui_click(w->snapshot_button);
	ui_expect("Delete the snapshot \"4.1\"?", GTK_RESPONSE_ACCEPT);
	ui_click(g_object_get_data(G_OBJECT(tab(w, 1)), "tab-close"));
	ui_click(w->snapshot_button);
	CHECK_TABS(w, "4.2", "Run 1 First", "1.2");

	/* Not during a calibration */
	ui_menu(w, "Start calibration");
	ui_click(g_object_get_data(G_OBJECT(tab(w, 1)), "tab-close")); // no question comes
	CHECK(ui_tabs(w) == 4);
}

/* ---- Correcting the watch or the lift angle ---- */

#define CORRECT "Correct watch or lift angle"

static GtkWidget *lift_spin(GtkWidget *dialog)
{
	return ui_nth(dialog, GTK_TYPE_SPIN_BUTTON, 0);
}

static int can_apply(GtkWidget *dialog)
{
	return gtk_widget_get_sensitive(
		gtk_dialog_get_widget_for_response(GTK_DIALOG(dialog), GTK_RESPONSE_ACCEPT));
}

static void only_this_one(GtkWidget *dialog, void *data)
{
	UNUSED(data);
	CHECK_SHOWN(dialog, "Run 1 was measured at 21600 bph with a lift angle of 52°.");
	CHECK_SHOWN(dialog, "All the 2 runs and snapshots measured with 52°");
	CHECK(!gtk_widget_get_visible(ui_button(dialog, "Also make it the watch of the session")));
	CHECK(gtk_spin_button_get_value(GTK_SPIN_BUTTON(lift_spin(dialog))) == 52);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(lift_spin(dialog)), 50);
	tg_toggle_set(ui_button(dialog, "Only this run or snapshot"), TRUE);
}

static void back_to_52(GtkWidget *dialog, void *data)
{
	UNUSED(data);
	CHECK_NOT_SHOWN(dialog, "Only this run or snapshot"); // no other has 50
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(lift_spin(dialog)), 52);
}

static void watch_that_does_not_fit(GtkWidget *dialog, void *data)
{
	UNUSED(data);
	GtkComboBox *watches = GTK_COMBO_BOX(ui_nth(dialog, GTK_TYPE_COMBO_BOX, 0));
	CHECK(gtk_combo_box_set_active_id(watches, "Fast"));
	CHECK_SHOWN(dialog, "This watch is set to 28800 bph, but the measurement was taken at 21600 bph");
	CHECK(!can_apply(dialog));
	CHECK(gtk_combo_box_set_active_id(watches, ""));
	CHECK(can_apply(dialog) && gtk_widget_get_sensitive(lift_spin(dialog)));
	CHECK_NOT_SHOWN(dialog, "This watch is set to");
}

static void all_with_a_watch(GtkWidget *dialog, void *data)
{
	UNUSED(data);
	GtkComboBox *watches = GTK_COMBO_BOX(ui_nth(dialog, GTK_TYPE_COMBO_BOX, 0));
	CHECK(gtk_combo_box_set_active_id(watches, "Old"));
	CHECK(gtk_spin_button_get_value(GTK_SPIN_BUTTON(lift_spin(dialog))) == 44);
	CHECK(!gtk_widget_get_sensitive(lift_spin(dialog))); // it is that of the watch
	CHECK(gtk_widget_get_visible(ui_button(dialog, "Also make it the watch of the session")));
	CHECK(can_apply(dialog));
}

static double mean_amplitude(const struct output_panel *op)
{
	return trend_stats_mean(&op->trend->amp);
}

static void test_lift_angle(struct main_window *w)
{
	CHECK(w->la == 52);
	set_watch(w, "Fast", 28800, 52);
	set_watch(w, "Old", 21600, 44);
	ui_signal(w);
	ui_readings(w, 5, 3, 280);
	ui_click(w->snapshot_button);
	ui_click(w->stop_button);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(w->la_spin_button), 48);
	ui_click(w->record_button);
	ui_readings(w, 5, 3, 280);
	ui_click(w->stop_button);
	CHECK_TABS(w, "Run 2", "Run 1", "1.1");
	CHECK(!g_action_get_enabled(G_ACTION(w->lift_angle_action))); // on the real-time tab
	struct output_panel *run2 = ui_select_tab(w, 1), *snap = ui_select_tab(w, 3);
	struct output_panel *run = ui_select_tab(w, 2);
	double snap_amp = snap->snst->amp;
	CHECK(snap_amp > 0 && fabs(mean_amplitude(run) - 280) < 0.1);

	/* One of them: its amplitudes are in proportion, its rates the same, and its notes say so */
	ui_expect_do(CORRECT, GTK_RESPONSE_CANCEL, only_this_one, NULL);
	ui_menu(w, "Correct watch or lift angle…");
	CHECK(run->snst->la == 52 && !run->snst->notes);
	ui_expect_do(CORRECT, GTK_RESPONSE_ACCEPT, only_this_one, NULL);
	ui_menu(w, "Correct watch or lift angle…");
	CHECK(run->snst->la == 50 && snap->snst->la == 52);
	CHECK(fabs(mean_amplitude(run) - 280 * 50 / 52.0) < 0.1);
	CHECK(fabs(trend_stats_mean(&run->trend->rate) - 3) < 0.01);
	CHECK_TEXT(run->snst->notes, "Lift angle corrected from 52° to 50°: amplitudes recalculated.");
	CHECK(gtk_spin_button_get_value(GTK_SPIN_BUTTON(w->la_spin_button)) == 50);
	CHECK(w->la == 48); // that of the live measurement is another one

	/* Corrected back, it is as it was measured */
	ui_expect_do(CORRECT, GTK_RESPONSE_ACCEPT, back_to_52, NULL);
	ui_menu(w, "Correct watch or lift angle…");
	CHECK(fabs(mean_amplitude(run) - 280) < 0.1);
	CHECK_TEXT(run->snst->notes, "to 50°: amplitudes recalculated.\nLift angle corrected from 50° to 52°");

	/* A watch of another beat rate cannot be the right one */
	ui_expect_do(CORRECT, GTK_RESPONSE_ACCEPT, watch_that_does_not_fit, NULL);
	ui_menu(w, "Correct watch or lift angle…");
	CHECK(run->snst->la == 52); // applied without changing anything

	/* All those of the same lift angle, and the watch of the session */
	ui_expect_do(CORRECT, GTK_RESPONSE_ACCEPT, all_with_a_watch, NULL);
	ui_menu(w, "Correct watch or lift angle…");
	CHECK_DIALOGS_DONE();
	CHECK(run->snst->la == 44 && snap->snst->la == 44 && run2->snst->la == 48);
	CHECK(fabs(snap->snst->amp - snap_amp * 44 / 52) < 0.1);
	CHECK(fabs(mean_amplitude(run2) - 280) < 0.1);
	CHECK_TEXT(w->project.watch_label, "Old");
}

/* ---- Saved watches ---- */

static void type_name(GtkWidget *dialog, void *name)
{
	gtk_editable_set_text(GTK_EDITABLE(ui_nth(dialog, GTK_TYPE_ENTRY, 0)), name);
}

static void check_prefilled(GtkWidget *dialog, void *data)
{
	CHECK_SHOWN(dialog, data);
	CHECK(!strcmp(gtk_editable_get_text(GTK_EDITABLE(ui_nth(dialog, GTK_TYPE_ENTRY, 0))), "Diver"));
}

static void choose_watch(struct main_window *w, const char *name)
{
	CHECK(gtk_combo_box_set_active_id(GTK_COMBO_BOX(w->watch_combo_box), name));
	ui_settle();
}

static void set_live(struct main_window *w, int bph, double la)
{
	set_bph_combo(w, bph); // as chosen in the list
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(w->la_spin_button), la);
	CHECK(w->bph == bph && w->la == la);
}

static int has_watch(struct main_window *w, const char *name, int bph, double la)
{
	int b;
	double l;
	return !get_watch(w, name, &b, &l) && b == bph && l == la;
}

static void test_watches(struct main_window *w)
{
	CHECK(!selected_watch(w) && !gtk_widget_get_sensitive(w->watch_delete_button));
	set_live(w, 28800, 50);
	ui_expect("Save watch", GTK_RESPONSE_CANCEL);
	ui_click(w->watch_save_button);

	/* A name that cannot be is asked for again */
	ui_expect_do("Save watch", GTK_RESPONSE_ACCEPT, type_name, "  ");
	ui_expect("Please enter a name of up to 64 characters", GTK_RESPONSE_CLOSE);
	ui_expect_do("Save watch", GTK_RESPONSE_ACCEPT, type_name, "a[b]");
	ui_expect("Please enter a name of up to 64 characters", GTK_RESPONSE_CLOSE);
	ui_expect_do("Save watch", GTK_RESPONSE_ACCEPT, type_name, " Diver ");
	ui_click(w->watch_save_button);
	CHECK_DIALOGS_DONE();
	CHECK(has_watch(w, "Diver", 28800, 50));
	CHECK(!g_strcmp0(selected_watch(w), "Diver") && !g_strcmp0(w->project.watch_label, "Diver"));

	/* Other settings are no longer those of the watch; saved with its name, they replace them
	 * only if it is confirmed */
	set_live(w, 28800, 53);
	CHECK(!selected_watch(w));
	ui_expect_do("Save watch", GTK_RESPONSE_ACCEPT, check_prefilled, "(28800 bph, lift angle 53 deg)");
	ui_expect("A watch named \"Diver\" already exists.", GTK_RESPONSE_NO);
	ui_expect("Save watch", GTK_RESPONSE_CANCEL);
	ui_click(w->watch_save_button);
	CHECK_DIALOGS_DONE();
	CHECK(has_watch(w, "Diver", 28800, 50));
	ui_expect("Save watch", GTK_RESPONSE_ACCEPT);
	ui_expect("A watch named \"Diver\" already exists.", GTK_RESPONSE_YES);
	ui_click(w->watch_save_button);
	CHECK_DIALOGS_DONE();
	CHECK(has_watch(w, "Diver", 28800, 53) && !g_strcmp0(selected_watch(w), "Diver"));

	/* Choosing one applies its settings */
	set_live(w, 0, 44);
	ui_expect_do("Save watch", GTK_RESPONSE_ACCEPT, type_name, "Pocket");
	ui_click(w->watch_save_button);
	CHECK(has_watch(w, "Pocket", 0, 44));
	choose_watch(w, "Diver");
	CHECK(w->bph == 28800 && w->la == 53 && !strcmp(w->project.watch_label, "Diver"));
	choose_watch(w, "");
	CHECK(w->bph == 28800 && w->la == 53 && !w->project.watch_label); // the settings stay

	/* Deleted after asking; the settings stay too */
	choose_watch(w, "Pocket");
	ui_expect("Delete the saved watch \"Pocket\"?", GTK_RESPONSE_NO);
	ui_click(w->watch_delete_button);
	CHECK(watch_exists(w, "Pocket"));
	ui_expect("Delete the saved watch \"Pocket\"?", GTK_RESPONSE_YES);
	ui_click(w->watch_delete_button);
	CHECK_DIALOGS_DONE();
	CHECK(!watch_exists(w, "Pocket") && !selected_watch(w) && w->la == 44);
	choose_watch(w, "Diver");
}

/* The program started again: the watch is still there, chosen, and with its settings */
static void test_watches_again(struct main_window *w)
{
	CHECK(!g_strcmp0(selected_watch(w), "Diver"));
	CHECK(w->bph == 28800 && w->la == 53);
	CHECK(!watch_exists(w, "Pocket"));
}

static void test_watch_of_session(struct main_window *w)
{
	set_watch(w, "One", 21600, 52);
	set_watch(w, "Two", 21600, 49);
	watch_populate(w, NULL);
	choose_watch(w, "One"); // nothing is measured: no question
	ui_signal(w);
	ui_readings(w, 3, 0, 280);
	ui_click(w->snapshot_button);

	/* On the tab of a snapshot its settings are shown, and no watch */
	ui_select_tab(w, 1);
	CHECK(!selected_watch(w) && !gtk_widget_get_sensitive(w->watch_combo_box));
	ui_select_tab(w, 0);
	CHECK(!g_strcmp0(selected_watch(w), "One"));

	/* With measurements it asks. Cancelled, the choice is put back. */
	ui_expect("Use the watch \"Two\" for this session?", GTK_RESPONSE_CANCEL);
	choose_watch(w, "Two");
	CHECK(!g_strcmp0(selected_watch(w), "One") && w->la == 52);
	CHECK(!strcmp(w->project.watch_label, "One"));
	ui_expect("Use the watch \"Two\" for this session?", 2); // associate
	choose_watch(w, "Two");
	CHECK(ui_tabs(w) == 2 && w->la == 49 && !strcmp(w->project.watch_label, "Two"));
	CHECK(ui_select_tab(w, 1)->snst->la == 52); // what was measured does not change
	ui_select_tab(w, 0);
	ui_expect("Remove the watch from this session?", 2);
	choose_watch(w, "");
	CHECK(!w->project.watch_label && ui_tabs(w) == 2);

	/* A new session for it: the changes are asked for as always */
	ui_expect("Use the watch \"One\" for this session?", 1);
	ui_expect("Save the changes to the current session?", GTK_RESPONSE_CANCEL);
	choose_watch(w, "One");
	CHECK(ui_tabs(w) == 2 && !selected_watch(w) && !w->project.watch_label);
	ui_expect("Use the watch \"One\" for this session?", 1);
	ui_expect("Save the changes to the current session?", GTK_RESPONSE_REJECT);
	choose_watch(w, "One");
	CHECK_DIALOGS_DONE();
	CHECK(ui_tabs(w) == 1 && w->run_number == 1 && w->recording);
	CHECK(!g_strcmp0(selected_watch(w), "One") && w->la == 52);
	CHECK(!strcmp(w->project.watch_label, "One"));
}

int main(void)
{
	ui_init();
	ui_run("runs and snapshots", test_runs);
	ui_run("pause and stop", test_pause);
	ui_run("marks of events", test_marks);
	ui_run("combining runs", test_combine);
	ui_run("deleting", test_delete);
	ui_run("correcting the lift angle", test_lift_angle);
	ui_run("saved watches", test_watches);
	ui_run_again("saved watches, started again", test_watches_again);
	ui_run("the watch of the session", test_watch_of_session);
	ui_finish();
	return 0;
}
