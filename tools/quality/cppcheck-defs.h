/* Definitions for cppcheck only (make lint-cppcheck, --include). cppcheck is
 * not given the GLib and Cairo headers, so it does not know the version
 * macros the code tests in #if, and reports a syntax error. The values only
 * have to make those tests evaluate; they are not used to build anything. */

#define GLIB_CHECK_VERSION(major, minor, micro) 1
#define CAIRO_VERSION 11800
#define CAIRO_VERSION_ENCODE(major, minor, micro) ((major)*10000 + (minor)*100 + (micro))

/* Defined by the build (AM_CPPFLAGS) */
#ifndef PROGRAM_NAME
#define PROGRAM_NAME "tg-expert"
#endif
#ifndef VERSION
#define VERSION "cppcheck"
#endif
#ifndef DOCDIR
#define DOCDIR ""
#endif
#ifndef LOCALEDIR
#define LOCALEDIR ""
#endif
