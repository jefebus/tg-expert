/*
    tg
    Copyright (C) 2015 Marcello Mamino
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

#include "tg.h"
#include <inttypes.h>
#include <stddef.h>

#define LABEL_SIZE 64

#define XSTR(X) STR(X)
#define STR(X) #X
#define LABEL_SIZE_STR XSTR(LABEL_SIZE)

#ifdef _WIN32
// My own implementation of %a
// because I'm sick of bugs in __mingw_fprintf()

static char hex_digit(uint64_t n)
{
	if(n < 10)
		return (char)n + '0';
	else
		return (char)n - 10 + 'a';
}

static int write_hex_double(FILE *f, double d)
{
	uint64_t bd;
	memcpy(&bd, &d, sizeof(bd));
	uint64_t mantissa = bd << 12;
	uint64_t exponent = (bd >> 52) & 0x7ff;
	uint64_t sign = bd >> 63;

	// nan or inf = error
	if(exponent == 0x7ff) return 1;

	if(sign && fprintf(f, "-") < 0) return 1;

	if(exponent == 0) {
		if(mantissa) {
			exponent = 1;
			if(fprintf(f, "0x0") < 0) return 1;
		} else {
			return 0 > fprintf(f, "0x0p+0");
		}
	} else {
		if(fprintf(f, "0x1") < 0) return 1;
	}

	if(mantissa && fprintf(f, ".") < 0) return 1;
	for(; mantissa; mantissa <<= 4)
		if(fprintf(f, "%c", hex_digit(mantissa >> 60)) < 0) return 1;

	int exp = (int)exponent - 1023;
	if(fprintf(f, "p%c", exp < 0 ? '-' : '+') < 0) return 1;
	return 0 > fprintf(f, "%d", abs(exp));
}

static int parse_hex_digit(char c)
{
	if('0' <= c && c <= '9') return c - '0';
	if('a' <= c && c <= 'f') return 10 + c - 'a';
	if('A' <= c && c <= 'F') return 10 + c - 'A';
	return -1;
}

/* The digits after the point, each worth 1/16 of the one before, up to the exponent or the
 * end. place is the worth of the digit before them. NULL if one is not a digit. */
static const char *parse_hex_fraction(const char *t, double place, double *d)
{
	while(*++t && *t != 'p' && *t != 'P') {
		place /= 16;
		int n = parse_hex_digit(*t);
		if(n < 0) return NULL;
		*d += place * n;
	}
	return t;
}

/* A number as printf("%a") writes it: a sign, 0x, one digit, a fraction and an exponent */
static int parse_hex_double(FILE *f, double *d)
{
	char s[64];
	const char *t = s;
	if(1 != fscanf(f, "%63[0-9a-fA-F.xXpP+-]", s)) return 1;
	double place = *t == '-' ? -1 : 1;
	if(*t == '+' || *t == '-') t++;
	if(t[0] != '0' || (t[1] != 'x' && t[1] != 'X')) return 1;
	t += 2;
	int n = parse_hex_digit(*t);
	if(n < 0) return 1;
	*d = place * n;
	if(!*++t) return 0;
	if(*t == '.' && !(t = parse_hex_fraction(t, place, d))) return 1;
	if(!*t) return 0;
	char *end;
	long int radix = strtol(t + 1, &end, 10);
	if(*end) return 1;
	*d *= pow(2, radix);
	return 0;
}
#endif

static int serialize_uint64_t(FILE *f, uint64_t x)
{
	return 0 > fprintf(f, "I%" PRIu64 ";\n", x);
}

static int scan_uint64_t(FILE *f, uint64_t *x)
{
	int n = 0;
	return 1 != fscanf(f, " I%" SCNu64 ";%n", x, &n) || !n;
}

static int serialize_int64_t(FILE *f, int64_t x)
{
	return 0 > fprintf(f, "I%" PRId64 ";\n", x);
}

static int scan_int64_t(FILE *f, int64_t *x)
{
	int n = 0;
	return 1 != fscanf(f, " I%" SCNd64 ";%n", x, &n) || !n;
}

static int serialize_int(FILE *f, int x)
{
	return serialize_int64_t(f, x);
}

static int scan_int(FILE *f, int *x)
{
	int64_t y;
	if(scan_int64_t(f, &y) || y < INT_MIN || y > INT_MAX) return 1;
	*x = y;
	return 0;
}

static int serialize_double(FILE *f, double x)
{
#ifdef _WIN32
	if(fprintf(f, "I") < 0) return 1;
	if(write_hex_double(f, x)) return 1;
	return 0 > fprintf(f, ";\n");
#else
	return 0 > fprintf(f, "I%a;\n", x);
#endif
}

static int scan_double(FILE *f, double *x)
{
	int n = 0;
#ifdef _WIN32
	if(0 != fscanf(f, " I%n", &n) || !n) return 1;
	if(parse_hex_double(f, x)) return 1;
	n = 0;
	if(0 != fscanf(f, ";%n", &n) || !n) return 1;
	return 0;
#else
	return 1 != fscanf(f, " I%la;%n", x, &n) || !n;
#endif
}

static int serialize_float(FILE *f, float x)
{
	return serialize_double(f, x);
}

static int scan_float(FILE *f, float *x)
{
	double y;
	if(scan_double(f, &y)) return 1;
	*x = y;
	return 0;
}

static int serialize_string(FILE *f, const char *s)
{
	if(0 > fprintf(f, "S%" PRIu64 ";", (uint64_t)strlen(s))) return 1;
	return 0 > fprintf(f, "%s;\n", s);
}

/* The mark that opens a structure. fscanf() gives no count, as %n is not one: EOF if there is
 * nothing left, and n is not set if it is anything else. */
static int scan_struct_start(FILE *f)
{
	int n = 0;
	return fscanf(f, " T;%n", &n) == EOF || !n;
}

/* The most bytes of a string read by scan_string() when its caller gives no limit: the
 * names of tabs and runs are a few words */
#define SCAN_STRING_MAX (1 << 16)

/* Reads a string of at most max_l - 1 bytes (SCAN_STRING_MAX if max_l is 0) into *s, which is
 * allocated if it is NULL and must be big enough if it is not. The length comes from the file,
 * so it is bounded before it is used as a size (l + 1 would wrap at 2^64 - 1). If it fails
 * what was allocated is left in *s, for the caller to free. */
static int scan_string(FILE *f, char **s, uint64_t max_l, uint64_t *len)
{
	uint64_t l;
	int n = 0;
	if(1 != fscanf(f, " S%" SCNu64 ";%n", &l, &n) || !n) return 1;
	if(l >= (max_l ? max_l : SCAN_STRING_MAX)) return 1;
	if(!*s) {
		*s = malloc(l + 1);
		if(!*s) return 1;
	}
	if(l + 1 != fread(*s, 1, l + 1, f)) return 1;
	if((*s)[l] != ';') return 1;
	(*s)[l] = 0;
	if(len) *len = l;
	return 0;
}

/* Strings of user text (project metadata and notes). Unlike scan_string(), the length
 * is limited before allocating, malloc is checked, and the text must be UTF-8 without
 * embedded NUL bytes. An empty string is stored as NULL. *s must be NULL on entry and
 * is NULL after a failure. */
static int scan_text(FILE *f, char **s, size_t max_bytes)
{
	uint64_t l;
	int n = 0;
	*s = NULL;
	if(1 != fscanf(f, " S%" SCNu64 ";%n", &l, &n) || !n) return 1;
	if(l > max_bytes) return 1;
	char *t = malloc(l + 1);
	if(!t) return 1;
	if(l + 1 != fread(t, 1, l + 1, f) || t[l] != ';') goto error;
	t[l] = 0;
	if(strlen(t) != l || !g_utf8_validate(t, -1, NULL)) goto error;
	if(!l) {
		free(t);
		return 0;
	}
	*s = t;
	return 0;
error:
	free(t);
	return 1;
}

int project_text_valid(const char *text, size_t max_bytes)
{
	if(!text) return 1;
	return strlen(text) <= max_bytes && g_utf8_validate(text, -1, NULL);
}

static int days_in_month(int year, int month)
{
	static const int days[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
	if(month == 2 && ((year % 4 == 0 && year % 100) || year % 400 == 0)) return 29;
	return days[month - 1];
}

static int date_digits(const char *s, int n)
{
	int v = 0;
	for(int i = 0; i < n; i++) {
		if(s[i] < '0' || s[i] > '9') return -1;
		v = v * 10 + s[i] - '0';
	}
	return v;
}

/* Accepts "", "YYYY", "YYYY-MM" and "YYYY-MM-DD" (year 1000 to 9999). The precision
 * is kept as typed: nothing is completed and no time zone is involved. */
int project_date_valid(const char *date)
{
	if(!date || !*date) return 1;
	size_t len = strlen(date);
	if(len != 4 && len != 7 && len != 10) return 0;
	int year = date_digits(date, 4);
	if(year < 1000) return 0;
	if(len == 4) return 1;
	if(date[4] != '-') return 0;
	int month = date_digits(date + 5, 2);
	if(month < 1 || month > 12) return 0;
	if(len == 7) return 1;
	if(date[7] != '-') return 0;
	int day = date_digits(date + 8, 2);
	return day >= 1 && day <= days_in_month(year, month);
}

static const struct {
	const char *label;
	size_t offset;
	size_t max_bytes;
} project_fields[] = {{"title", offsetof(struct project_metadata, title), PROJECT_FIELD_MAX},
	{"project-reference", offsetof(struct project_metadata, project_reference),
		PROJECT_FIELD_MAX},
	{"watch-label", offsetof(struct project_metadata, watch_label), PROJECT_FIELD_MAX},
	{"owner", offsetof(struct project_metadata, owner), PROJECT_FIELD_MAX},
	{"last-service-date", offsetof(struct project_metadata, last_service_date),
		PROJECT_FIELD_MAX},
	{"notes", offsetof(struct project_metadata, notes), PROJECT_NOTES_MAX}};
#define PROJECT_FIELD_COUNT ((int)(sizeof(project_fields) / sizeof(project_fields[0])))

static char **project_field(struct project_metadata *m, int i)
{
	return (char **)((char *)m + project_fields[i].offset);
}

void project_metadata_init(struct project_metadata *m)
{
	memset(m, 0, sizeof(*m));
}

void project_metadata_free(struct project_metadata *m)
{
	for(int i = 0; i < PROJECT_FIELD_COUNT; i++) {
		char **p = project_field(m, i);
		free(*p);
		*p = NULL;
	}
}

int project_metadata_copy(struct project_metadata *dst, const struct project_metadata *src)
{
	struct project_metadata t;
	project_metadata_init(&t);
	for(int i = 0; i < PROJECT_FIELD_COUNT; i++) {
		const char *from = *project_field((struct project_metadata *)src, i);
		if(from && *from && !(*project_field(&t, i) = strdup(from))) {
			project_metadata_free(&t);
			return 1;
		}
	}
	project_metadata_free(dst);
	*dst = t;
	return 0;
}

int project_metadata_is_empty(const struct project_metadata *m)
{
	for(int i = 0; i < PROJECT_FIELD_COUNT; i++) {
		const char *p = *project_field((struct project_metadata *)m, i);
		if(p && *p) return 0;
	}
	return 1;
}

static int serialize_uint64_t_array(FILE *f, uint64_t *a, uint64_t len)
{
	uint64_t i;
	if(0 > fprintf(f, "A%" PRIu64 ";\n", len)) return 1;
	for(i = 0; i < len; i++)
		if(serialize_uint64_t(f, a[i])) return 1;
	return 0;
}

static int scan_uint64_t_array(FILE *f, uint64_t **a, uint64_t max_l, uint64_t *len)
{
	uint64_t l, i;
	int n = 0;
	if(1 != fscanf(f, " A%" SCNu64 ";%n", &l, &n) || !n) return 1;
	if(l > (max_l ? max_l : INT_MAX)) return 1;
	if(!*a) {
		*a = malloc((l ? l : 1) * sizeof(uint64_t));
		if(!*a) return 1;
	}
	for(i = 0; i < l; i++)
		if(scan_uint64_t(f, *a + i)) return 1;
	if(len) *len = l;
	return 0;
}

static int serialize_bool_array(FILE *f, const unsigned char *a, uint64_t len)
{
	uint64_t i;
	if(0 > fprintf(f, "A%" PRIu64 ";\n", len)) return 1;
	for(i = 0; i < len; i++)
		if(serialize_int(f, a[i])) return 1;
	return 0;
}

static int scan_bool_array(FILE *f, unsigned char **a, uint64_t max_l, uint64_t *len)
{
	uint64_t l, i;
	int n = 0;
	if(1 != fscanf(f, " A%" SCNu64 ";%n", &l, &n) || !n) return 1;
	if(l > (max_l ? max_l : INT_MAX)) return 1;
	if(!*a) {
		*a = malloc((l ? l : 1) * sizeof(**a));
		if(!*a) return 1;
	}
	for(i = 0; i < l; i++) {
		int j;
		if(scan_int(f, &j)) return 1;
		(*a)[i] = !!j;
	}
	if(len) *len = l;
	return 0;
}

static int serialize_float_array(FILE *f, float *a, uint64_t len)
{
	uint64_t i;
	if(0 > fprintf(f, "A%" PRIu64 ";\n", len)) return 1;
	for(i = 0; i < len; i++)
		if(serialize_float(f, a[i])) return 1;
	return 0;
}

static int scan_float_array(FILE *f, float **a, uint64_t max_l, uint64_t *len)
{
	uint64_t l, i;
	int n = 0;
	if(1 != fscanf(f, " A%" SCNu64 ";%n", &l, &n) || !n) return 1;
	if(l > (max_l ? max_l : INT_MAX)) return 1;
	if(!*a) {
		*a = malloc((l ? l : 1) * sizeof(float));
		if(!*a) return 1;
	}
	for(i = 0; i < l; i++)
		if(scan_float(f, *a + i)) return 1;
	if(len) *len = l;
	return 0;
}

static int scan_int_array(FILE *f, int **a, uint64_t max_l, uint64_t *len)
{
	uint64_t l, i;
	int n = 0;
	if(1 != fscanf(f, " A%" SCNu64 ";%n", &l, &n) || !n) return 1;
	if(l > (max_l ? max_l : INT_MAX)) return 1;
	if(!*a) {
		*a = malloc((l ? l : 1) * sizeof(**a));
		if(!*a) return 1;
	}
	for(i = 0; i < l; i++)
		if(scan_int(f, *a + i)) return 1;
	if(len) *len = l;
	return 0;
}

static int make_label(FILE *f, const char *l)
{
	return 0 > fprintf(f, "L%s;\n", l);
}

static int scan_label(FILE *f, char *l)
{
	int n = 0;
	return 1 != fscanf(f, " L%" LABEL_SIZE_STR "[^;];%n", l, &n) || !n;
}

static int eat_object(FILE *f);

static int eat_semicolon(FILE *f)
{
	char c;
	return 1 != fscanf(f, "%c", &c) || c != ';';
}

static int eat_string(FILE *f)
{
	uint64_t l;
	int n = 0;
	if(1 != fscanf(f, "%" SCNu64 ";%n", &l, &n) || !n) return 1;
	if(fseek(f, l, SEEK_CUR)) return 1;
	return eat_semicolon(f);
}

static int eat_array(FILE *f)
{
	uint64_t l;
	int n = 0;
	if(1 != fscanf(f, "%" SCNu64 ";%n", &l, &n) || !n) return 1;
	for(; l; l--)
		if(eat_object(f)) return 1;
	return 0;
}

static int eat_struct(FILE *f)
{
	char l[LABEL_SIZE + 1];
	if(eat_semicolon(f)) return 1;
	for(;;) {
		if(scan_label(f, l)) return 1;
		if(!strcmp("__end__", l)) return 0;
		if(eat_object(f)) return 1;
	}
}

static int eat_union(FILE *f)
{
	char l[LABEL_SIZE + 1];
	return eat_semicolon(f) || scan_label(f, l) || eat_object(f);
}

/* Skips a value of any type: what a newer version wrote and this one does not know */
static int eat_object(FILE *f)
{
	char c;
	if(1 != fscanf(f, " %c", &c)) return 1;
	int n = 0;
	switch(c) {
	case 'I': return 0 != fscanf(f, "%*[^;];%n", &n) || !n;
	case 'S': return eat_string(f);
	case 'A': return eat_array(f);
	case 'T': return eat_struct(f);
	case 'U': return eat_union(f);
	default: return 1;
	}
}

static int serialize_struct_begin(FILE *f)
{
	return 0 > fprintf(f, "T;\n");
}

static int serialize_struct_end(FILE *f)
{
	return make_label(f, "__end__");
}

static int serialize_union_begin(FILE *f, char *s)
{
	if(fprintf(f, "U;\n") < 0) return 1;
	return make_label(f, s);
}

/* A number of a structure, by its label in the file: written and read from tables */
enum field_type {
	FIELD_INT,
	FIELD_INT64,
	FIELD_UINT64,
	FIELD_DOUBLE
};

struct field {
	const char *label;
	enum field_type type;
	size_t offset; // in the structure it belongs to
};

static int serialize_field(FILE *f, const struct field *field, const void *structure)
{
	const void *value = (const char *)structure + field->offset;
	if(make_label(f, field->label)) return 1;
	switch(field->type) {
	case FIELD_INT: return serialize_int(f, *(const int *)value);
	case FIELD_INT64: return serialize_int64_t(f, *(const int64_t *)value);
	case FIELD_UINT64: return serialize_uint64_t(f, *(const uint64_t *)value);
	case FIELD_DOUBLE: return serialize_double(f, *(const double *)value);
	}
	return 1;
}

static int scan_field(FILE *f, const struct field *field, void *structure)
{
	void *value = (char *)structure + field->offset;
	debug("serializer: scanning %s\n", field->label);
	switch(field->type) {
	case FIELD_INT: return scan_int(f, value);
	case FIELD_INT64: return scan_int64_t(f, value);
	case FIELD_UINT64: return scan_uint64_t(f, value);
	case FIELD_DOUBLE: return scan_double(f, value);
	}
	return 1;
}

static int serialize_project_metadata(FILE *f, const struct project_metadata *m)
{
	if(project_metadata_is_empty(m)) return 0; // absent equals empty
	for(int i = 0; i < PROJECT_FIELD_COUNT; i++)
		if(!project_text_valid(*project_field((struct project_metadata *)m, i),
			   project_fields[i].max_bytes))
			return 1;
	if(!project_date_valid(m->last_service_date)) return 1;

	if(make_label(f, "project-metadata")) return 1;
	if(serialize_struct_begin(f)) return 1;
	if(make_label(f, "schema-version")) return 1;
	if(serialize_int(f, PROJECT_SCHEMA_VERSION)) return 1;
	for(int i = 0; i < PROJECT_FIELD_COUNT; i++) {
		const char *p = *project_field((struct project_metadata *)m, i);
		if(!p || !*p) continue;
		if(make_label(f, project_fields[i].label)) return 1;
		if(serialize_string(f, p)) return 1;
	}
	return serialize_struct_end(f);
}

/* The index in project_fields of a label, or -1 if it is not one of them */
static int project_field_index(const char *label)
{
	for(int i = 0; i < PROJECT_FIELD_COUNT; i++)
		if(!strcmp(project_fields[i].label, label)) return i;
	return -1;
}

static int scan_schema_version(FILE *f)
{
	int v;
	return scan_int(f, &v) || v < 1;
}

/* Reads the struct after the "project-metadata" label. Unknown labels (written by a
 * newer version) are skipped. On failure *m may hold partial data: the caller frees it. */
static int scan_project_metadata(FILE *f, struct project_metadata *m)
{
	char l[LABEL_SIZE + 1];
	int seen[PROJECT_FIELD_COUNT] = {0};
	int have_version = 0;
	if(scan_struct_start(f)) return 1;
	for(;;) {
		if(scan_label(f, l)) return 1;
		if(!strcmp("__end__", l)) break;
		if(!strcmp("schema-version", l)) {
			if(have_version++ || scan_schema_version(f)) return 1;
			continue;
		}
		int i = project_field_index(l);
		if(i < 0) {
			if(eat_object(f)) return 1;
			continue;
		}
		if(seen[i]++) return 1;
		if(scan_text(f, project_field(m, i), project_fields[i].max_bytes)) return 1;
	}
	return !project_date_valid(m->last_service_date);
}

/* A mark of an event on the Trend: its time, kind and text */
static int serialize_mark(FILE *f, const struct trend_mark *m)
{
	if(serialize_struct_begin(f)) return 1;
	if(make_label(f, "t") || serialize_float(f, m->t)) return 1;
	if(make_label(f, "kind") || serialize_int(f, m->kind)) return 1;
	if(m->text[0] && (make_label(f, "text") || serialize_string(f, m->text))) return 1;
	return serialize_struct_end(f);
}

/* One field of a mark; 1 on a format error. Unknown fields are skipped. */
static int scan_mark_field(FILE *f, const char *l, struct trend_mark *m, int *have_t)
{
	if(!strcmp("t", l)) {
		*have_t = 1;
		return scan_float(f, &m->t);
	}
	if(!strcmp("kind", l)) return scan_int(f, &m->kind);
	if(strcmp("text", l)) return eat_object(f);
	char *text = NULL;
	if(scan_text(f, &text, TREND_MARK_TEXT_MAX)) return 1;
	if(text) snprintf(m->text, sizeof(m->text), "%s", text);
	free(text);
	return 0;
}

/* Returns 1 on a format error. A mark that does not make sense (an unknown kind, from a
 * newer version, is a note) is left with kind -1, for the caller to skip it. */
static int scan_mark(FILE *f, struct trend_mark *m)
{
	char l[LABEL_SIZE + 1];
	int have_t = 0;
	memset(m, 0, sizeof(*m));
	if(scan_struct_start(f)) return 1;
	for(;;) {
		if(scan_label(f, l)) return 1;
		if(!strcmp("__end__", l)) break;
		if(scan_mark_field(f, l, m, &have_t)) return 1;
	}
	if(m->kind < 0 || m->kind >= TREND_MARK_KINDS) m->kind = TREND_MARK_NOTE;
	if(!have_t || !isfinite(m->t) || m->t < 0) m->kind = -1;
	return 0;
}

#define TREND_FIELD(TYPE, A) {#A, TYPE, offsetof(struct trend, A)}
/* The settings a Trend was recorded with */
static const struct field trend_fields[] = {
	TREND_FIELD(FIELD_INT, bph),
	TREND_FIELD(FIELD_DOUBLE, la),
	TREND_FIELD(FIELD_INT, cal),
	TREND_FIELD(FIELD_INT, nominal_sr),
	TREND_FIELD(FIELD_INT, is_light),
	TREND_FIELD(FIELD_INT, algorithm_custom),
	TREND_FIELD(FIELD_INT, full)};
#undef TREND_FIELD

/* The arrays of a Trend, one per value of its readings */
enum trend_array {
	TREND_ARRAY_T,
	TREND_ARRAY_RATE,
	TREND_ARRAY_AMP,
	TREND_ARRAY_BE,
	TREND_ARRAY_POSITION,
	TREND_ARRAY_SETTLING,
	// Since 0.13.0; older versions skip unknown labels
	TREND_ARRAY_TIC_AMP,
	TREND_ARRAY_TOC_AMP,
	TREND_ARRAY_COUNT
};

static const char *const trend_array_labels[TREND_ARRAY_COUNT] = {
	"t", "rate", "amp", "be", "position", "settling", "tic_amp", "toc_amp"};

static int trend_array_is_int(enum trend_array a)
{
	return a == TREND_ARRAY_POSITION || a == TREND_ARRAY_SETTLING;
}

static int serialize_trend_value(FILE *f, const struct trend_sample *x, enum trend_array a)
{
	switch(a) {
	case TREND_ARRAY_T: return serialize_float(f, x->t);
	case TREND_ARRAY_RATE: return serialize_float(f, x->rate);
	case TREND_ARRAY_AMP: return serialize_float(f, x->amp);
	case TREND_ARRAY_BE: return serialize_float(f, x->be);
	case TREND_ARRAY_POSITION: return serialize_int(f, x->position);
	case TREND_ARRAY_SETTLING: return serialize_int(f, x->settling);
	case TREND_ARRAY_TIC_AMP: return serialize_float(f, x->tic_amp);
	case TREND_ARRAY_TOC_AMP: return serialize_float(f, x->toc_amp);
	default: return 1;
	}
}

static int serialize_trend_array(FILE *f, const struct trend *t, enum trend_array a)
{
	if(make_label(f, trend_array_labels[a])) return 1;
	if(0 > fprintf(f, "A%d;\n", t->count)) return 1;
	for(int i = 0; i < t->count; i++)
		if(serialize_trend_value(f, &t->samples[i], a)) return 1;
	return 0;
}

/* Long-term trend: the settings, the elapsed time and one array per value.
 * The statistics are not stored, they are computed again on loading. */
static int serialize_trend(FILE *f, const struct trend *t)
{
	if(serialize_struct_begin(f)) return 1;
	for(size_t i = 0; i < G_N_ELEMENTS(trend_fields); i++)
		if(serialize_field(f, &trend_fields[i], t)) return 1;
	if(make_label(f, "elapsed")) return 1;
	if(serialize_double(f, trend_elapsed(t))) return 1;
	for(int a = 0; a < TREND_ARRAY_COUNT; a++)
		if(serialize_trend_array(f, t, a)) return 1;
	// Since 0.15.0, one entry per mark; older versions skip unknown labels
	for(int i = 0; i < t->mark_count; i++)
		if(make_label(f, "mark") || serialize_mark(f, &t->marks[i])) return 1;
	return serialize_struct_end(f);
}

/* What is read of a Trend before it is known to be usable */
struct trend_scan {
	struct trend *trend; // its settings only
	double elapsed;
	void *values[TREND_ARRAY_COUNT]; // of float or int, NULL if not in the file
	uint64_t count[TREND_ARRAY_COUNT];
	struct trend_mark *marks;
	int mark_count;
};

static void trend_scan_free(struct trend_scan *scan)
{
	for(int a = 0; a < TREND_ARRAY_COUNT; a++)
		free(scan->values[a]);
	free(scan->marks);
}

static int scan_trend_array(FILE *f, struct trend_scan *scan, enum trend_array a)
{
	if(scan->values[a]) return 1; // twice in the file
	int failed;
	if(trend_array_is_int(a)) {
		int *values = NULL;
		failed = scan_int_array(f, &values, TREND_MAX_SAMPLES, &scan->count[a]);
		scan->values[a] = values;
	} else {
		float *values = NULL;
		failed = scan_float_array(f, &values, TREND_MAX_SAMPLES, &scan->count[a]);
		scan->values[a] = values;
	}
	return failed;
}

static int scan_trend_mark(FILE *f, struct trend_scan *scan)
{
	struct trend_mark m;
	if(scan_mark(f, &m)) return 1;
	if(m.kind < 0 || scan->mark_count >= TREND_MAX_MARKS) return 0; // left out
	if(!scan->marks) {
		scan->marks = malloc(TREND_MAX_MARKS * sizeof(*scan->marks));
		if(!scan->marks) return 1;
	}
	scan->marks[scan->mark_count++] = m;
	return 0;
}

/* The value after a label of a Trend; unknown ones are skipped */
static int scan_trend_item(FILE *f, const char *label, struct trend_scan *scan)
{
	if(!strcmp("mark", label)) return scan_trend_mark(f, scan);
	if(!strcmp("elapsed", label)) return scan_double(f, &scan->elapsed);
	for(int a = 0; a < TREND_ARRAY_COUNT; a++)
		if(!strcmp(trend_array_labels[a], label)) return scan_trend_array(f, scan, a);
	for(size_t i = 0; i < G_N_ELEMENTS(trend_fields); i++)
		if(!strcmp(trend_fields[i].label, label))
			return scan_field(f, &trend_fields[i], scan->trend);
	return eat_object(f);
}

static int trend_scan_has(const struct trend_scan *scan, enum trend_array a)
{
	return scan->values[a] && scan->count[a] == scan->count[TREND_ARRAY_T];
}

/* Older histories may omit amplitudes, positions and settling markers */
static int trend_scan_complete(const struct trend_scan *scan)
{
	static const enum trend_array required[] = {
		TREND_ARRAY_T, TREND_ARRAY_RATE, TREND_ARRAY_BE};
	static const enum trend_array optional[] = {
		TREND_ARRAY_AMP, TREND_ARRAY_POSITION, TREND_ARRAY_SETTLING};
	for(size_t i = 0; i < G_N_ELEMENTS(required); i++)
		if(!trend_scan_has(scan, required[i])) return 0;
	for(size_t i = 0; i < G_N_ELEMENTS(optional); i++)
		if(scan->values[optional[i]] && !trend_scan_has(scan, optional[i])) return 0;
	return 1;
}

/* Puts the readings and the marks in the Trend; 1 if they are not usable */
static int trend_scan_apply(const struct trend_scan *scan)
{
	struct trend *t = scan->trend;
	void *const *v = scan->values;
	const int count = (int)scan->count[TREND_ARRAY_T];
	if(!trend_scan_complete(scan)) return 1;
	const struct trend_readings readings = {.count = count,
		.t = v[TREND_ARRAY_T],
		.rate = v[TREND_ARRAY_RATE],
		.amp = v[TREND_ARRAY_AMP],
		.be = v[TREND_ARRAY_BE],
		.position = v[TREND_ARRAY_POSITION],
		.settling = v[TREND_ARRAY_SETTLING]};
	if(trend_set_samples(t, &readings, scan->elapsed)) return 1;
	/* The tic and toc amplitudes are optional (files of older versions have none);
	 * if they do not fit the readings they are left out, not the Trend */
	if(trend_scan_has(scan, TREND_ARRAY_TIC_AMP) && trend_scan_has(scan, TREND_ARRAY_TOC_AMP) &&
		trend_set_tic_toc(t, v[TREND_ARRAY_TIC_AMP], v[TREND_ARRAY_TOC_AMP], count))
		debug("serializer: unusable tic/toc amplitudes, ignored\n");
	// The marks are optional too, and one outside the recording is left out
	for(int i = 0; i < scan->mark_count; i++) {
		const struct trend_mark *m = &scan->marks[i];
		if(m->t > trend_elapsed(t) || trend_add_mark(t, m->t, m->kind, m->text))
			debug("serializer: unusable mark, ignored\n");
	}
	return 0;
}

/* Returns 1 on a format error. *trend is NULL if the data is not usable. */
static int scan_trend(FILE *f, struct trend **trend)
{
	char l[LABEL_SIZE + 1];
	*trend = NULL;
	if(scan_struct_start(f)) return 1;
	struct trend_scan scan = {.trend = trend_new()};
	if(!scan.trend) return 1;
	int failed = 0;
	while(!(failed = scan_label(f, l)) && strcmp("__end__", l))
		if((failed = scan_trend_item(f, l, &scan))) break;
	if(!failed && !trend_scan_apply(&scan)) {
		*trend = scan.trend;
	} else {
		if(!failed) debug("serializer: unusable trend, ignored\n");
		trend_free(scan.trend);
	}
	trend_scan_free(&scan);
	return failed;
}

/* When a number of a snapshot is written. Older versions skip the labels they do not
 * know, so what is optional is only left out to keep the files small. */
enum snapshot_field_use {
	WRITE_ALWAYS,
	WRITE_IF_NONZERO,  // a double
	WRITE_IF_ZERO_SET, // the 0 ms of the graphs is known
	WRITE_IF_DATED,	   // the time of the snapshot is known
	WRITE_APART	   // by serialize_snapshot_identity()
};

struct snapshot_field {
	struct field field;
	int in_pb; // in the processing_buffers of the snapshot
	enum snapshot_field_use use;
};

#define SNAPSHOT_FIELD(TYPE, A, USE) {{#A, TYPE, offsetof(struct snapshot, A)}, 0, USE}
#define PB_FIELD(TYPE, A, USE) {{"pb->" #A, TYPE, offsetof(struct processing_buffers, A)}, 1, USE}
/* In the order they are written */
static const struct snapshot_field snapshot_fields[] = {
	PB_FIELD(FIELD_INT, sample_rate, WRITE_ALWAYS),
	PB_FIELD(FIELD_DOUBLE, period, WRITE_ALWAYS),
	PB_FIELD(FIELD_DOUBLE, waveform_max, WRITE_ALWAYS),
	PB_FIELD(FIELD_INT, tic, WRITE_ALWAYS),
	PB_FIELD(FIELD_INT, toc, WRITE_ALWAYS),
	PB_FIELD(FIELD_DOUBLE, tic_pulse, WRITE_ALWAYS),
	PB_FIELD(FIELD_DOUBLE, toc_pulse, WRITE_ALWAYS),
	PB_FIELD(FIELD_DOUBLE, tic_fall_offset, WRITE_IF_NONZERO),
	PB_FIELD(FIELD_DOUBLE, toc_fall_offset, WRITE_IF_NONZERO),
	PB_FIELD(FIELD_INT, zero_set, WRITE_IF_ZERO_SET),
	PB_FIELD(FIELD_DOUBLE, tic_zero, WRITE_IF_ZERO_SET),
	PB_FIELD(FIELD_DOUBLE, toc_zero, WRITE_IF_ZERO_SET),
	SNAPSHOT_FIELD(FIELD_INT, is_old, WRITE_ALWAYS),
	SNAPSHOT_FIELD(FIELD_INT, rate_only, WRITE_ALWAYS),
	SNAPSHOT_FIELD(FIELD_UINT64, timestamp, WRITE_ALWAYS),
	SNAPSHOT_FIELD(FIELD_INT64, wall_time, WRITE_IF_DATED),
	SNAPSHOT_FIELD(FIELD_INT, nominal_sr, WRITE_ALWAYS),
	SNAPSHOT_FIELD(FIELD_INT, bph, WRITE_ALWAYS),
	SNAPSHOT_FIELD(FIELD_DOUBLE, la, WRITE_ALWAYS),
	SNAPSHOT_FIELD(FIELD_INT, cal, WRITE_ALWAYS),
	SNAPSHOT_FIELD(FIELD_INT, events_wp, WRITE_ALWAYS),
	SNAPSHOT_FIELD(FIELD_INT, amps_wp, WRITE_ALWAYS),
	SNAPSHOT_FIELD(FIELD_INT, signal, WRITE_ALWAYS),
	SNAPSHOT_FIELD(FIELD_INT, audio_status, WRITE_ALWAYS),
	SNAPSHOT_FIELD(FIELD_DOUBLE, sample_rate, WRITE_ALWAYS),
	SNAPSHOT_FIELD(FIELD_INT, guessed_bph, WRITE_ALWAYS),
	SNAPSHOT_FIELD(FIELD_INT, candidate_bph, WRITE_ALWAYS),
	SNAPSHOT_FIELD(FIELD_DOUBLE, rate, WRITE_ALWAYS),
	SNAPSHOT_FIELD(FIELD_DOUBLE, be, WRITE_ALWAYS),
	SNAPSHOT_FIELD(FIELD_DOUBLE, amp, WRITE_ALWAYS),
	SNAPSHOT_FIELD(FIELD_DOUBLE, trace_centering, WRITE_ALWAYS),
	SNAPSHOT_FIELD(FIELD_DOUBLE, trace_zoom, WRITE_ALWAYS),
	SNAPSHOT_FIELD(FIELD_INT, is_light, WRITE_ALWAYS),
	SNAPSHOT_FIELD(FIELD_INT, position, WRITE_ALWAYS),
	SNAPSHOT_FIELD(FIELD_INT, run, WRITE_APART),
	SNAPSHOT_FIELD(FIELD_INT64, run_start, WRITE_APART),
	SNAPSHOT_FIELD(FIELD_INT, snap, WRITE_APART)};
#undef SNAPSHOT_FIELD
#undef PB_FIELD

/* The structure of the snapshot where a field is */
static void *snapshot_field_owner(struct snapshot *s, const struct snapshot_field *sf)
{
	return sf->in_pb ? (void *)s->pb : (void *)s;
}

static int snapshot_field_written(struct snapshot *s, const struct snapshot_field *sf)
{
	const char *owner = snapshot_field_owner(s, sf);
	switch(sf->use) {
	case WRITE_ALWAYS: return 1;
	case WRITE_IF_NONZERO: {
		double value;
		memcpy(&value, owner + sf->field.offset, sizeof(value));
		return value != 0;
	}
	case WRITE_IF_ZERO_SET: return s->pb->zero_set;
	case WRITE_IF_DATED: return s->wall_time > 0;
	case WRITE_APART: return 0;
	}
	return 0;
}

static int serialize_snapshot_fields(FILE *f, struct snapshot *s)
{
	for(size_t i = 0; i < G_N_ELEMENTS(snapshot_fields); i++) {
		const struct snapshot_field *sf = &snapshot_fields[i];
		if(snapshot_field_written(s, sf) &&
			serialize_field(f, &sf->field, snapshot_field_owner(s, sf)))
			return 1;
	}
	return 0;
}

static int serialize_labelled_string(FILE *f, const char *label, const char *s)
{
	return make_label(f, label) || serialize_string(f, s);
}

/* A run is titled by its number, and the name given by the user (if any) goes in the
 * optional "run_name". "name" holds the whole title ("Run 2 name"), shown by older
 * programs and ignored when reading. */
static int serialize_run_name(FILE *f, int run, const char *name)
{
	char *title = run > 0 ? g_strdup_printf(_("Run %d"), run) : g_strdup(_("Run"));
	if(name) {
		char *t = g_strdup_printf("%s %s", title, name);
		g_free(title);
		title = t;
	}
	int failed = serialize_labelled_string(f, "name", title);
	g_free(title);
	if(failed) return 1;
	return name && serialize_labelled_string(f, "run_name", name);
}

/* An optional number: nothing is written if it is not known */
static int serialize_if_known(FILE *f, const char *label, int64_t value)
{
	if(value <= 0) return 0;
	return make_label(f, label) || serialize_int64_t(f, value);
}

/* What the snapshot or run is: its name, role, numbers and notes */
static int serialize_snapshot_identity(FILE *f, const struct snapshot *s, const char *name)
{
	if(s->saved_state) {
		if(serialize_run_name(f, s->run, name)) return 1;
		// Optional, older versions skip it and show a snapshot
		if(serialize_labelled_string(f, "role", "run")) return 1;
	} else if(name && serialize_labelled_string(f, "name", name))
		return 1;
	// The run, or the run a snapshot was taken in
	if(serialize_if_known(f, "run", s->run)) return 1;
	// When the run started, or the M of snapshot "N.M"
	if(s->saved_state ? serialize_if_known(f, "run_start", s->run_start)
			  : serialize_if_known(f, "snap", s->snap))
		return 1;
	if(!s->notes || !*s->notes) return 0;
	return !project_text_valid(s->notes, PROJECT_NOTES_MAX) ||
		serialize_labelled_string(f, "notes", s->notes);
}

static int serialize_labelled_floats(FILE *f, const char *label, float *a, int count)
{
	return make_label(f, label) || serialize_float_array(f, a, count);
}

static int serialize_snapshot_waveforms(FILE *f, const struct processing_buffers *p)
{
	if(serialize_labelled_floats(f, "pb->waveform", p->waveform, p->sample_count)) return 1;
	if(!p->smooth_waveform || p->smooth_count <= 0) return 0;
	return serialize_labelled_floats(
		f, "pb->smooth_waveform", p->smooth_waveform, p->smooth_count);
}

static int serialize_snapshot_events(FILE *f, const struct snapshot *s)
{
	if(make_label(f, "events")) return 1;
	if(serialize_uint64_t_array(f, s->events, s->events_count)) return 1;
	if(make_label(f, "events_tictoc")) return 1;
	return serialize_bool_array(f, s->events_tictoc, s->events_count);
}

static int serialize_snapshot_amplitudes(FILE *f, const struct snapshot *s)
{
	if(serialize_labelled_floats(f, "amps", s->amps, s->amps_count)) return 1;
	if(make_label(f, "amps_time")) return 1;
	return serialize_uint64_t_array(f, s->amps_time, s->amps_count);
}

static int serialize_snapshot(FILE *f, struct snapshot *s, char *name, const struct trend *trend)
{
	if(serialize_union_begin(f, "realtime-snapshot")) return 1;
	if(serialize_struct_begin(f)) return 1;
	if(serialize_snapshot_identity(f, s, name)) return 1;
	if(serialize_snapshot_waveforms(f, s->pb)) return 1;
	if(serialize_snapshot_events(f, s)) return 1;
	if(serialize_snapshot_fields(f, s)) return 1;
	if(serialize_snapshot_amplitudes(f, s)) return 1;
	// Older versions skip unknown labels
	if(trend && (make_label(f, "trend") || serialize_trend(f, trend))) return 1;
	return serialize_struct_end(f);
}

/* A snapshot while it is read */
struct snapshot_scan {
	struct snapshot *s;
	char *name;
	char *run_name; // the name a user gave a run
	struct trend *trend;
	uint64_t events_tictoc_count, amps_time_count; // as the file says
	int have_notes;
	int have_role;
};

static int scan_snapshot_name(FILE *f, struct snapshot_scan *scan)
{
	/* A second "name" would be read into the buffer of the first */
	return scan->name || scan_string(f, &scan->name, 0, NULL);
}

static int scan_snapshot_run_name(FILE *f, struct snapshot_scan *scan)
{
	return scan->run_name || scan_string(f, &scan->run_name, 0, NULL);
}

static int scan_snapshot_notes(FILE *f, struct snapshot_scan *scan)
{
	if(scan->have_notes++) return 1;
	return scan_text(f, &scan->s->notes, PROJECT_NOTES_MAX);
}

/* Unknown roles (from newer versions) load as plain snapshots */
static int scan_snapshot_role(FILE *f, struct snapshot_scan *scan)
{
	char *role = NULL;
	if(scan->have_role++) return 1;
	if(scan_text(f, &role, LABEL_SIZE)) return 1;
	// "saved-state": written before runs existed, it is a run too
	scan->s->saved_state = role && (!strcmp(role, "run") || !strcmp(role, "saved-state"));
	free(role);
	return 0;
}

static int scan_snapshot_waveform(FILE *f, struct snapshot_scan *scan)
{
	struct processing_buffers *p = scan->s->pb;
	uint64_t x;
	if(p->waveform || scan_float_array(f, &p->waveform, INT_MAX, &x)) return 1;
	p->sample_count = x;
	return 0;
}

static int scan_snapshot_smooth_waveform(FILE *f, struct snapshot_scan *scan)
{
	struct processing_buffers *p = scan->s->pb;
	uint64_t x;
	if(p->smooth_waveform || scan_float_array(f, &p->smooth_waveform, INT_MAX, &x)) return 1;
	p->smooth_count = x;
	return 0;
}

static int scan_snapshot_events(FILE *f, struct snapshot_scan *scan)
{
	struct snapshot *s = scan->s;
	uint64_t x;
	if(s->events || scan_uint64_t_array(f, &s->events, INT_MAX, &x)) return 1;
	s->events_count = x;
	return 0;
}

static int scan_snapshot_events_tictoc(FILE *f, struct snapshot_scan *scan)
{
	struct snapshot *s = scan->s;
	return s->events_tictoc ||
		scan_bool_array(f, &s->events_tictoc, INT_MAX, &scan->events_tictoc_count);
}

static int scan_snapshot_amps(FILE *f, struct snapshot_scan *scan)
{
	struct snapshot *s = scan->s;
	uint64_t x;
	if(s->amps || scan_float_array(f, &s->amps, INT_MAX, &x)) return 1;
	s->amps_count = x;
	return 0;
}

static int scan_snapshot_amps_time(FILE *f, struct snapshot_scan *scan)
{
	struct snapshot *s = scan->s;
	return s->amps_time ||
		scan_uint64_t_array(f, &s->amps_time, INT_MAX, &scan->amps_time_count);
}

static int scan_snapshot_trend(FILE *f, struct snapshot_scan *scan)
{
	return scan->trend || scan_trend(f, &scan->trend);
}

/* What a snapshot holds besides its numbers (snapshot_fields) */
static const struct {
	const char *label;
	int (*scan)(FILE *f, struct snapshot_scan *scan);
} snapshot_items[] = {
	{"name", scan_snapshot_name},
	{"run_name", scan_snapshot_run_name},
	{"notes", scan_snapshot_notes},
	{"role", scan_snapshot_role},
	{"pb->waveform", scan_snapshot_waveform},
	{"pb->smooth_waveform", scan_snapshot_smooth_waveform},
	{"events", scan_snapshot_events},
	{"events_tictoc", scan_snapshot_events_tictoc},
	{"amps", scan_snapshot_amps},
	{"amps_time", scan_snapshot_amps_time},
	{"trend", scan_snapshot_trend}};

/* The value after a label of a snapshot; unknown ones are skipped */
static int scan_snapshot_item(FILE *f, const char *label, struct snapshot_scan *scan)
{
	for(size_t i = 0; i < G_N_ELEMENTS(snapshot_items); i++)
		if(!strcmp(snapshot_items[i].label, label)) {
			debug("serializer: scanning %s\n", label);
			return snapshot_items[i].scan(f, scan);
		}
	for(size_t i = 0; i < G_N_ELEMENTS(snapshot_fields); i++)
		if(!strcmp(snapshot_fields[i].field.label, label))
			return scan_field(f, &snapshot_fields[i].field,
				snapshot_field_owner(scan->s, &snapshot_fields[i]));
	return eat_object(f);
}

static int scan_snapshot_struct(FILE *f, struct snapshot_scan *scan)
{
	char l[LABEL_SIZE + 1];
	if(scan_struct_start(f)) return 1;
	for(;;) {
		if(scan_label(f, l)) return 1;
		if(!strcmp("__end__", l)) return 0;
		if(scan_snapshot_item(f, l, scan)) return 1;
	}
}

static int snapshot_waveform_usable(const struct processing_buffers *p)
{
	if(!(p->period > 0) || p->sample_count < ceil(p->period)) return 0;
	return !p->smooth_waveform || p->smooth_count == (int)ceil(p->period);
}

static int optional_bph_valid(int bph)
{
	return !bph || (bph >= MIN_BPH && bph <= MAX_BPH);
}

/* The settings the snapshot was measured with */
static int snapshot_settings_usable(const struct snapshot *s)
{
	if(!s->timestamp || !s->nominal_sr) return 0;
	if(!optional_bph_valid(s->bph)) return 0;
	if(s->la < MIN_LA || s->la > MAX_LA) return 0;
	return s->cal >= MIN_CAL && s->cal <= MAX_CAL;
}

static int snapshot_results_usable(const struct snapshot *s)
{
	if(s->sample_rate <= 0) return 0;
	if(s->guessed_bph < MIN_BPH || s->guessed_bph > MAX_BPH) return 0;
	if(!optional_bph_valid(s->candidate_bph)) return 0;
	if(s->rate < -9999 || s->rate > 9999) return 0;
	if(s->be < 0 || s->be > 99.9) return 0;
	return !(s->amp < 0 || s->amp > 360);
}

static int snapshot_status_usable(const struct snapshot *s)
{
	if(s->rate_only != 0 && s->rate_only != 1) return 0;
	return s->audio_status >= AUDIO_STATUS_UNAVAILABLE && s->audio_status <= AUDIO_STATUS_OK;
}

static int index_valid(int i, int count)
{
	return i >= 0 && i < count;
}

/* The events fit together; older files have no events_tictoc, which is made up */
static int snapshot_events_usable(const struct snapshot_scan *scan)
{
	struct snapshot *s = scan->s;
	if(!s->events_count) return 1;
	if(!index_valid(s->events_wp, s->events_count) || !s->events) return 0;
	if(s->events_tictoc) return scan->events_tictoc_count == (uint64_t)s->events_count;
	s->events_tictoc = calloc(s->events_count, sizeof(*s->events_tictoc));
	return s->events_tictoc != NULL;
}

static int snapshot_amplitudes_usable(const struct snapshot_scan *scan)
{
	struct snapshot *s = scan->s;
	if(!s->amps) {
		s->amps_count = 0;
		s->amps_wp = 0;
	}
	if(!s->amps_count) return 1;
	return index_valid(s->amps_wp, s->amps_count) && s->amps_time &&
		scan->amps_time_count == (uint64_t)s->amps_count;
}

static int64_t possible_date(int64_t t)
{
	return t < 0 || t > (int64_t)253402300799 ? 0 : t; // 9999-12-31
}

/* Values that cannot be real but are not needed: dropped or put right, and the snapshot
 * is kept */
static void snapshot_drop_impossible(struct snapshot *s)
{
	struct processing_buffers *p = s->pb;
	// The graphs are drawn as without the zeros
	if(!(fabs(p->tic_zero) < p->period) || !(fabs(p->toc_zero) < p->period)) p->zero_set = 0;
	s->wall_time = possible_date(s->wall_time);
	s->run_start = possible_date(s->run_start);
	if(s->run < 0) s->run = 0;
	if(s->snap < 0 || s->saved_state) s->snap = 0;
	if(s->signal > NSTEPS) s->signal = NSTEPS;
	if(s->trace_zoom <= 0) s->trace_zoom = 1.0;
	// Files without a position (or with an unknown one) load as "not set"
	if(s->position < POS_NONE || s->position >= POS_COUNT) s->position = POS_NONE;
}

/* A run's name is the one its user gave it, without the "Run 2" that "name" holds for
 * older programs; runs without one have no name */
static void choose_snapshot_name(struct snapshot_scan *scan)
{
	if(scan->s->saved_state) {
		free(scan->name);
		scan->name = scan->run_name;
		if(scan->name && !*scan->name) {
			free(scan->name);
			scan->name = NULL;
		}
	} else
		free(scan->run_name);
	scan->run_name = NULL;
}

/* Checks what was read and completes it; 0 if the snapshot cannot be used */
static int finish_snapshot(struct snapshot_scan *scan)
{
	struct snapshot *s = scan->s;
	if(!snapshot_waveform_usable(s->pb) || !snapshot_settings_usable(s) ||
		!snapshot_results_usable(s) || !snapshot_status_usable(s) ||
		!snapshot_events_usable(scan) || !snapshot_amplitudes_usable(scan)) {
		debug("serializer: unusable snapshot\n");
		return 0;
	}
	snapshot_drop_impossible(s);
	choose_snapshot_name(scan);
	if(s->rate_only && !s->is_old) s->detection_status = DETECTION_STATUS_RATE_ONLY;
	return 1;
}

static void snapshot_scan_free(struct snapshot_scan *scan)
{
	struct snapshot *s = scan->s;
	trend_free(scan->trend);
	free(scan->run_name);
	free(scan->name);
	free(s->notes);
	free(s->pb->waveform);
	g_free(s->pb->smooth_waveform);
	free(s->pb);
	free(s->amps_time);
	free(s->amps);
	free(s->events_tictoc);
	free(s->events);
	free(s);
}

static int scan_snapshot(FILE *f, struct snapshot **s, char **name, struct trend **trend)
{
	char l[LABEL_SIZE + 1];
	int n = 0;
	*s = NULL;
	*name = NULL;
	*trend = NULL;
	if(0 != fscanf(f, " U;%n", &n) || !n) return 1;
	if(scan_label(f, l)) return 1;
	if(strcmp("realtime-snapshot", l)) return eat_object(f);

	struct snapshot_scan scan = {.s = tg_calloc(1, sizeof(struct snapshot))};
	scan.s->audio_status = AUDIO_STATUS_UNAVAILABLE;
	scan.s->pb = tg_calloc(1, sizeof(struct processing_buffers));
	if(scan_snapshot_struct(f, &scan) || !finish_snapshot(&scan)) {
		snapshot_scan_free(&scan);
		return 1;
	}
	*s = scan.s;
	*name = scan.name;
	*trend = scan.trend;
	return 0;
}

/* The most snapshots a file may declare (a session holds a few hundred at most) */
#define SNAPSHOT_LIST_MAX (1 << 20)

static void free_snapshot_list(
	struct snapshot ***s, char ***names, struct trend ***trends, uint64_t *cnt)
{
	for(uint64_t i = 0; i < *cnt; i++) {
		snapshot_destroy((*s)[i]);
		free((*names)[i]);
		trend_free((*trends)[i]);
	}
	free(*s);
	free(*names);
	free(*trends);
	*s = NULL;
	*names = NULL;
	*trends = NULL;
	*cnt = 0;
}

static int scan_snapshot_list(
	FILE *f, struct snapshot ***s, char ***names, struct trend ***trends, uint64_t *cnt)
{
	debug("serializer: scanning snapshot list\n");
	uint64_t i;
	int n = 0;
	*s = NULL;
	*names = NULL;
	*trends = NULL;
	*cnt = 0;
	if(1 != fscanf(f, " A%" SCNu64 ";%n", &i, &n) || !n) goto error;
	/* The count comes from the file: bound it before it is used as a size, or
	 * i * sizeof(...) can wrap around (2^61 * 8 is 0) and the loop below would
	 * write beyond the block */
	if(i > SNAPSHOT_LIST_MAX) goto error;
	/* calloc: scan_snapshot() leaves its entry untouched when it skips an unknown
	 * object, and the loop reads it to know whether a snapshot was read */
	*s = calloc(i ? i : 1, sizeof(struct snapshot *));
	*names = calloc(i ? i : 1, sizeof(char *));
	*trends = calloc(i ? i : 1, sizeof(struct trend *));
	if(!*s || !*names || !*trends) goto error;
	uint64_t j;
	for(j = 0; j < i; j++) {
		if(scan_snapshot(f, *s + *cnt, *names + *cnt, *trends + *cnt)) goto error;
		*cnt += !!(*s)[*cnt];
	}
	if(*cnt) {
		*s = realloc(*s, *cnt * sizeof(struct snapshot *));
		*names = realloc(*names, *cnt * sizeof(char *));
		*trends = realloc(*trends, *cnt * sizeof(struct trend *));
	} else {
		/* realloc() to size 0 is not defined: with nothing read, nothing is kept */
		free(*s);
		free(*names);
		free(*trends);
		*s = NULL;
		*names = NULL;
		*trends = NULL;
	}
	return 0;
error:
	debug("serializer: error in snapshot list\n");
	free_snapshot_list(s, names, trends, cnt);
	return 1;
}

int write_file(FILE *f, struct snapshot **s, char **names, struct trend **trends, uint64_t cnt,
	const struct project_metadata *meta)
{
	uint64_t i;
	if(make_label(f, "tg-timer-version")) return 1;
	if(serialize_string(f, VERSION)) return 1;
	if(make_label(f, "data")) return 1;
	if(serialize_struct_begin(f)) return 1;
	if(meta && serialize_project_metadata(f, meta)) return 1;
	if(make_label(f, "snapshot-list")) return 1;
	if(0 > fprintf(f, "A%" PRIu64 ";\n", cnt)) return 1;
	for(i = 0; i < cnt; i++)
		if(serialize_snapshot(f, s[i], names[i], trends ? trends[i] : NULL)) return 1;
	if(serialize_struct_end(f)) return 1;
	return 0;
}

static int csv_write_number(FILE *f, double value, char decimal)
{
	char number[64];
	if(!g_ascii_formatd(number, sizeof(number), "%.3f", value)) return 1;
	if(decimal != '.') {
		for(char *p = number; *p; p++)
			if(*p == '.') *p = decimal;
	}
	return fputs(number, f) == EOF;
}

/* How the numbers and the columns of a CSV file are written */
struct csv_style {
	char separator;
	char decimal;
};

/* Each of these writes one column and the separator after it */
static int csv_text_column(FILE *f, const struct csv_style *style, const char *text)
{
	return fputs(text, f) == EOF || fputc(style->separator, f) == EOF;
}

static int csv_number_column(FILE *f, const struct csv_style *style, double value)
{
	return csv_write_number(f, value, style->decimal) || fputc(style->separator, f) == EOF;
}

static int csv_int_column(FILE *f, const struct csv_style *style, int value)
{
	return fprintf(f, "%d", value) < 0 || fputc(style->separator, f) == EOF;
}

static int csv_trend_valid(const struct trend *t)
{
	return t && t->count >= 0 && t->count <= TREND_MAX_SAMPLES && (!t->count || t->samples);
}

/* A comma between the columns goes with a decimal point, a semicolon with a comma */
static int csv_style_valid(const struct csv_style *style)
{
	return (style->separator == ',' && style->decimal == '.') ||
		(style->separator == ';' && style->decimal == ',');
}

static int csv_reading_valid(const struct trend_sample *x)
{
	return x->position >= POS_NONE && x->position < POS_COUNT && isfinite(x->t) &&
		isfinite(x->rate) && isfinite(x->amp) && isfinite(x->be);
}

static int csv_write_header(FILE *f, const struct csv_style *style)
{
	const char *const headers[] = {_("Elapsed time (s)"), _("Position (code)"),
		_("Rate (s/day)"), _("Amplitude (degrees)"), _("Beat error (ms)"), _("Validity"),
		_("Beat rate (bph)"), _("Lift angle (degrees)"), _("Calibration (s/day)"),
		_("Sample rate (Hz)"), _("Algorithm"),
		/* TRANSLATORS: column of the exported data: the marks of events (winding,
		 * adjustment, note) since the previous reading */
		_("Marks")};
	if(fwrite("\xef\xbb\xbf", 1, 3, f) != 3) return 1;
	for(size_t i = 0; i < G_N_ELEMENTS(headers); i++) {
		if((i && fputc(style->separator, f) == EOF) || fputs(headers[i], f) == EOF)
			return 1;
	}
	return fputs("\r\n", f) == EOF;
}

static const char *csv_algorithm_name(const struct trend *t)
{
	if(t->algorithm_custom) return t->is_light ? _("Light (custom)") : _("Full (custom)");
	return t->is_light ? _("Light") : _("Full");
}

/* The values of a reading, without its marks */
static int csv_write_reading(FILE *f, const struct csv_style *style, const struct trend *t,
	const struct trend_sample *x)
{
	static const char *const position_codes[POS_COUNT] = {
		"", "DU", "DD", "CU", "CD", "CL", "CR"};
	if(csv_number_column(f, style, x->t) ||
		csv_text_column(f, style, position_codes[x->position]) ||
		csv_number_column(f, style, x->rate))
		return 1;
	if(x->amp > 0 ? csv_number_column(f, style, x->amp) : csv_text_column(f, style, ""))
		return 1;
	return csv_number_column(f, style, x->be) ||
		csv_text_column(f, style, x->settling ? _("Settling") : _("Valid")) ||
		csv_int_column(f, style, t->bph) || csv_number_column(f, style, t->la) ||
		csv_number_column(f, style, t->cal / 10.0) ||
		csv_int_column(f, style, t->nominal_sr) ||
		csv_text_column(f, style, csv_algorithm_name(t));
}

/* "Kind: text" of a mark, with any quote doubled */
static int csv_write_mark(FILE *f, const struct trend_mark *m)
{
	const char *kind = trend_mark_kind_name(m->kind);
	gchar *text = m->text[0] ? g_strdup_printf("%s: %s", kind, m->text) : g_strdup(kind);
	int failed = 0;
	for(const char *p = text; *p && !failed; p++)
		failed = (*p == '"' && fputc('"', f) == EOF) || fputc(*p, f) == EOF;
	g_free(text);
	return failed;
}

/* The marks since the previous reading (up to this one), in quotes, as "Winding;
 * Adjustment: regulator +2". *mark is the first one not seen yet. */
static int csv_write_marks(FILE *f, const struct trend *t, int reading, int *mark)
{
	const double from = reading ? t->samples[reading - 1].t : -1;
	const double to = t->samples[reading].t;
	int quoted = 0;
	for(; *mark < t->mark_count && t->marks[*mark].t <= to; (*mark)++) {
		const struct trend_mark *m = &t->marks[*mark];
		if(m->t <= from) continue;
		if(fputs(quoted ? "; " : "\"", f) == EOF || csv_write_mark(f, m)) return 1;
		quoted = 1;
	}
	return quoted && fputc('"', f) == EOF;
}

int write_trend_csv(FILE *f, const struct trend *t, char separator, char decimal)
{
	const struct csv_style style = {separator, decimal};
	if(!f || !csv_trend_valid(t) || !csv_style_valid(&style)) return 1;
	if(csv_write_header(f, &style)) return 1;
	int mark = 0;
	for(int i = 0; i < t->count; i++) {
		if(!csv_reading_valid(&t->samples[i])) return 1;
		if(csv_write_reading(f, &style, t, &t->samples[i]) ||
			csv_write_marks(f, t, i, &mark) || fputs("\r\n", f) == EOF)
			return 1;
	}
	return ferror(f) ? 1 : 0;
}

/* The version of the program that wrote the file, and the start of its data */
static int scan_file_header(FILE *f)
{
	char lbl[LABEL_SIZE + 1];
	char *l = lbl;
	if(scan_label(f, l) || strcmp("tg-timer-version", l)) return 1;
	if(scan_string(f, &l, LABEL_SIZE, NULL)) return 1;
	debug("serializer: read version %s\n", l);
	if(scan_label(f, l) || strcmp("data", l)) return 1;
	debug("serializer: found data structure\n");
	return scan_struct_start(f);
}

/* Nothing but spaces is left */
static int scan_end_of_file(FILE *f)
{
	char c;
	if(1 != fscanf(f, " %c", &c)) return 0;
	debug("serializer: stray char %c (%d) after end\n", c, c);
	return 1;
}

/* The contents of "data"; a file without a list of snapshots is not valid */
static int scan_file_data(FILE *f, struct snapshot ***s, char ***names, struct trend ***trends,
	uint64_t *cnt, struct project_metadata *m)
{
	char l[LABEL_SIZE + 1];
	int found_snapshot_list = 0;
	int found_metadata = 0;
	for(;;) {
		if(scan_label(f, l)) return 1;
		if(!strcmp("__end__", l)) return !found_snapshot_list;
		if(!strcmp("snapshot-list", l)) {
			if(*s || scan_snapshot_list(f, s, names, trends, cnt)) return 1;
			found_snapshot_list = 1;
		} else if(!strcmp("project-metadata", l)) {
			if(found_metadata++ || scan_project_metadata(f, m)) return 1;
		} else if(eat_object(f))
			return 1;
	}
}

int read_file(FILE *f, struct snapshot ***s, char ***names, struct trend ***trends, uint64_t *cnt,
	struct project_metadata *meta)
{
	debug("serializer: reading file\n");
	struct project_metadata local;
	struct project_metadata *m = meta ? meta : &local;
	project_metadata_init(m);
	*cnt = 0;
	*s = NULL;
	*names = NULL;
	*trends = NULL;
	if(scan_file_header(f)) return 1;
	if(scan_file_data(f, s, names, trends, cnt, m) || scan_end_of_file(f)) {
		debug("serializer: read error\n");
		project_metadata_free(m);
		free_snapshot_list(s, names, trends, cnt);
		return 1;
	}
	debug("serializer: end of data structure\n");
	if(!meta) project_metadata_free(&local);
	return 0;
}
