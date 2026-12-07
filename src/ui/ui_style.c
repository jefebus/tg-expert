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

/* Loads the stylesheet of the window. style.css is compiled into the
 * program as a GResource (tg-expert.gresource.xml, built by make). */

#include "tg.h"
#include "ui_style.h"

#define STYLE_RESOURCE "/io/github/jefebus/tg-expert/style.css"

void ui_style_init(void)
{
	static int done = 0;
	if(done) return;
	done = 1;
	GdkScreen *screen = gdk_screen_get_default();
	if(!screen) return;
	GtkCssProvider *provider = gtk_css_provider_new();
	gtk_css_provider_load_from_resource(provider, STYLE_RESOURCE);
	gtk_style_context_add_provider_for_screen(
		screen, GTK_STYLE_PROVIDER(provider), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	g_object_unref(provider);
}
