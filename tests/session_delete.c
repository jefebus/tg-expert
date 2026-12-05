/* TG-35: deleting runs and snapshots.
 *
 * What goes with a deleted run, that nothing is renumbered, that the number
 * of a deleted run is not given again, and that a session saved after
 * deleting reopens without snapshots of missing runs. Built like
 * tests/serializer_metadata.c: it includes computer.c and is linked with the
 * serializer and src/core/session.c. */
#include <assert.h>

#include "../src/core/computer.c"

#define CHECK(X)                                                        \
	do {                                                            \
		if(!(X)) {                                              \
			fprintf(stderr, "line %d: %s\n", __LINE__, #X); \
			abort();                                        \
		}                                                       \
	} while(0)

static struct snapshot *make_entry(int saved_state, int run, int snap)
{
	struct snapshot *s = calloc(1, sizeof(*s));
	s->pb = calloc(1, sizeof(*s->pb));
	s->pb->waveform = calloc(100, sizeof(float));
	s->pb->sample_count = 100;
	s->pb->period = 50;
	s->pb->waveform_max = 1;
	s->pb->sample_rate = 48000;
	s->timestamp = 1;
	s->nominal_sr = 48000;
	s->bph = 21600;
	s->la = 52;
	s->guessed_bph = 21600;
	s->sample_rate = 48000;
	s->trace_zoom = 1;
	s->audio_status = AUDIO_STATUS_UNAVAILABLE;
	s->saved_state = saved_state;
	s->run = run;
	s->snap = saved_state ? 0 : snap;
	return s;
}

/* A session as the tabs show it: run 3 with 3.2 and 3.1, run 2 with 2.1,
 * run 1 without snapshots, and a snapshot of an older file (no run) */
enum {
	R3,
	S3_2,
	S3_1,
	R2,
	S2_1,
	R1,
	OLD,
	N
};

static void make_session(struct snapshot **s)
{
	s[R3] = make_entry(1, 3, 0);
	s[S3_2] = make_entry(0, 3, 2);
	s[S3_1] = make_entry(0, 3, 1);
	s[R2] = make_entry(1, 2, 0);
	s[S2_1] = make_entry(0, 2, 1);
	s[R1] = make_entry(1, 1, 0);
	s[OLD] = make_entry(0, 0, 0);
}

static void free_session(struct snapshot **s, int n)
{
	for(int i = 0; i < n; i++)
		if(s[i]) snapshot_destroy(s[i]);
}

static const struct snapshot *const *entries(struct snapshot **s)
{
	return (const struct snapshot *const *)s;
}

static void test_marks(void)
{
	struct snapshot *s[N];
	make_session(s);
	unsigned char d[N];

	/* The snapshots taken in each run */
	CHECK(session_run_snapshot_count(entries(s), N, 3) == 2);
	CHECK(session_run_snapshot_count(entries(s), N, 2) == 1);
	CHECK(session_run_snapshot_count(entries(s), N, 1) == 0);
	CHECK(session_run_snapshot_count(entries(s), N, 0) == 0); // older files: no run

	/* A snapshot goes alone: its siblings and its run stay */
	CHECK(session_delete_marks(entries(s), N, S3_2, d) == 1);
	for(int i = 0; i < N; i++)
		CHECK(d[i] == (i == S3_2));

	/* A run goes with its snapshots, and only with them */
	CHECK(session_delete_marks(entries(s), N, R3, d) == 3);
	CHECK(d[R3] && d[S3_2] && d[S3_1]);
	CHECK(!d[R2] && !d[S2_1] && !d[R1] && !d[OLD]);

	/* A run without snapshots */
	CHECK(session_delete_marks(entries(s), N, R1, d) == 1);
	CHECK(d[R1] && !d[R2] && !d[OLD]);

	/* A snapshot of an older file, without a run */
	CHECK(session_delete_marks(entries(s), N, OLD, d) == 1);
	CHECK(d[OLD] && !d[R1]);

	/* Not an entry: nothing */
	CHECK(session_delete_marks(entries(s), N, -1, d) == 0);
	CHECK(session_delete_marks(entries(s), N, N, d) == 0);
	for(int i = 0; i < N; i++)
		CHECK(!d[i]);

	/* Nothing was renumbered */
	CHECK(s[R2]->run == 2 && s[S2_1]->run == 2 && s[S2_1]->snap == 1);
	CHECK(s[S3_1]->snap == 1 && s[S3_2]->snap == 2);
	free_session(s, N);
}

static void test_next_run_number(void)
{
	struct snapshot *s[N];
	make_session(s);
	CHECK(session_next_run_number(entries(s), N, 0) == 4);
	CHECK(session_next_run_number(entries(s), N, 3) == 4);

	/* Deleting the highest run (3) does not give its number again */
	unsigned char d[N];
	CHECK(session_delete_marks(entries(s), N, R3, d) == 3);
	struct snapshot *left[N];
	int n = 0;
	for(int i = 0; i < N; i++) {
		if(d[i])
			snapshot_destroy(s[i]);
		else
			left[n++] = s[i];
	}
	CHECK(n == N - 3);
	CHECK(session_next_run_number(entries(left), n, 0) == 3); // without the mark it would be
	CHECK(session_next_run_number(entries(left), n, 3) == 4); // with it, it is not
	CHECK(session_next_run_number(entries(left), n, 7) == 8);
	CHECK(session_next_run_number(NULL, 0, 0) == 1);
	free_session(left, n);
}

/* Save the session after deleting run 3 and snapshot 2.1, reopen it */
static void test_save_reopen(void)
{
	struct snapshot *s[N];
	make_session(s);
	char *names[N] = {"tres", NULL, "uno", "dos", NULL, NULL, "viejo"};
	unsigned char run3[N], snap21[N];
	CHECK(session_delete_marks(entries(s), N, R3, run3) == 3);
	CHECK(session_delete_marks(entries(s), N, S2_1, snap21) == 1);

	struct snapshot *left[N];
	char *left_names[N];
	int n = 0;
	for(int i = 0; i < N; i++) {
		if(run3[i] || snap21[i]) continue;
		left[n] = s[i];
		left_names[n++] = names[i];
	}
	CHECK(n == 3); // runs 2 and 1, and the snapshot of the older file

	FILE *f = tmpfile();
	CHECK(f && write_file(f, left, left_names, NULL, n, NULL) == 0);
	rewind(f);
	struct snapshot **r = NULL;
	char **rn = NULL;
	struct trend **rt = NULL;
	uint64_t count = 0;
	CHECK(read_file(f, &r, &rn, &rt, &count, NULL) == 0);
	fclose(f);
	CHECK(count == 3);

	/* No snapshot refers to a run that is not in the file, and the numbers
	 * are those they had */
	int runs[8] = {0};
	for(uint64_t i = 0; i < count; i++)
		if(r[i]->saved_state) {
			CHECK(r[i]->run > 0 && r[i]->run < 8);
			runs[r[i]->run] = 1;
		}
	CHECK(!runs[3] && runs[2] && runs[1]);
	for(uint64_t i = 0; i < count; i++)
		if(!r[i]->saved_state && r[i]->run > 0) CHECK(runs[r[i]->run]);
	CHECK(session_run_snapshot_count((const struct snapshot *const *)r, (int)count, 2) == 0);
	CHECK(session_run_snapshot_count((const struct snapshot *const *)r, (int)count, 3) == 0);
	CHECK(r[0]->saved_state && r[0]->run == 2);
	CHECK(r[1]->saved_state && r[1]->run == 1);
	CHECK(!r[2]->saved_state && r[2]->run == 0 && !strcmp(rn[2], "viejo"));
	/* Reopened, the next run follows the highest left in the file */
	CHECK(session_next_run_number((const struct snapshot *const *)r, (int)count, 0) == 3);

	for(uint64_t i = 0; i < count; i++) {
		snapshot_destroy(r[i]);
		free(rn[i]);
		trend_free(rt[i]);
	}
	free(r);
	free(rn);
	free(rt);
	free_session(s, N);
}

int main(void)
{
	test_marks();
	test_next_run_number();
	test_save_reopen();
	return 0;
}
