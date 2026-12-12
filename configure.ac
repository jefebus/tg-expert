define([tg_version], m4_normalize(m4_include([version])))
AC_CONFIG_MACRO_DIRS([m4])

AC_INIT([tg-expert], [tg_version], [], [tg-expert], [https://github.com/jefebus/tg-expert])
AM_INIT_AUTOMAKE([-Wall foreign subdir-objects])

AC_PROG_CC
AC_CHECK_LIB([pthread], [pthread_mutex_init], [], [AC_MSG_ERROR([pthread not found])])
AC_CHECK_LIB([m], [sqrt], [], [AC_MSG_ERROR([libm not found])])
PKG_CHECK_MODULES([GTK], [gtk4 >= 4.8 glib-2.0])
# The API of GTK 4.8 (Debian 12): what later versions deprecate or add is
# reported as a warning when building against them
AC_SUBST([GTK_VERSION_DEFS], ["-DGDK_VERSION_MIN_REQUIRED=GDK_VERSION_4_8 -DGDK_VERSION_MAX_ALLOWED=GDK_VERSION_4_8"])
PKG_CHECK_MODULES([PORTAUDIO], [portaudio-2.0])
PKG_CHECK_MODULES([FFTW], [fftw3f])
# The PDF report (TG-16) is written with Cairo's PDF backend and PangoCairo.
# Both come with GTK 3; checked here so that a Cairo without PDF is reported.
PKG_CHECK_MODULES([CAIRO_PDF], [cairo-pdf pangocairo fontconfig cairo-ft])

# The level of the input in the operating system (src/ui/input_volume*.c): WASAPI on
# Windows, Core Audio on macOS, and on Linux libpulse, which is optional: without it
# the audio settings show the level but cannot change it.
AS_IF([test x$OS = xWindows_NT],
      [INPUT_VOLUME_LIBS="-lole32"],
      [test x`uname -s` = xDarwin],
      [INPUT_VOLUME_LIBS="-framework CoreAudio -framework CoreFoundation"],
      [PKG_CHECK_MODULES([PULSE], [libpulse],
                         [AC_DEFINE([HAVE_PULSE], [1], [The input volume is set through libpulse])],
                         [AC_MSG_WARN([libpulse not found: the level of the input cannot be changed from the program])])])
AC_SUBST([INPUT_VOLUME_LIBS])

# style.css and the other resources of the window are compiled into the program
AC_PATH_PROG([GLIB_COMPILE_RESOURCES], [glib-compile-resources])
AS_IF([test x$GLIB_COMPILE_RESOURCES = x], [AC_MSG_ERROR([glib-compile-resources not found (it comes with GLib's development files)])])

AC_CHECK_TOOL([WINDRES], [windres])
AC_PATH_PROG([TYPST], [typst])
AC_PATH_PROG([PNGQUANT], [pngquant])
AC_PATH_PROG([MSGFMT], [msgfmt])
AC_PATH_PROG([MSGMERGE], [msgmerge])
AC_PATH_PROG([MSGATTRIB], [msgattrib])
AC_PATH_PROG([XGETTEXT], [xgettext])
AM_CONDITIONAL([HAVE_MSGFMT], [test x$MSGFMT != x])
AS_IF([test x$MSGFMT = x], [AC_MSG_WARN([msgfmt not found: the program will be built without translations])])
AM_CONDITIONAL([HAVE_TYPST], [test x$TYPST != x])
AC_PATH_PROG([DOXYGEN], [doxygen])
AM_CONDITIONAL([HAVE_DOXYGEN], [test x$DOXYGEN != x])
AM_CONDITIONAL([HAVE_WINDRES], [test x$WINDRES != x])

AM_CONDITIONAL([BE_WINDOWS], [test x$OS = xWindows_NT])
AM_COND_IF([BE_WINDOWS], [AC_CONFIG_LINKS([icons/tg-timer.ico:icons/tg-timer.ico])])

CC_CHECK_LDFLAGS([-Wl,--as-needed], [AC_SUBST([AM_LDFLAGS], [-Wl,--as-needed])], [])
CC_CHECK_CFLAGS_APPEND([-Wall -Wextra], [], [])

AC_OUTPUT([Makefile icons/Makefile po/Makefile])

AC_MSG_RESULT([
        $PACKAGE_NAME $VERSION
        =====

        prefix:                 ${prefix}

        compiler:               ${CC}
        cflags:                 ${CFLAGS} ${AM_CFLAGS}
        ldflags:                ${LDFLAGS} ${AM_LDFLAGS}
])
