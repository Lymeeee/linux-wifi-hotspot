//
// Created by lakinduakash on 13/04/19.
//
/*
Copyright (c) 2021, lakinduaksh
        All rights reserved.

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions are met:

* Redistributions of source code must retain the above copyright notice, this
list of conditions and the following disclaimer.

* Redistributions in binary form must reproduce the above copyright notice,
        this list of conditions and the following disclaimer in the documentation
and/or other materials provided with the distribution.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
        IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE
        FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
        CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

 */

#include <gtk/gtk.h>
#include "qr_ui.h"

void open_qr(GtkWidget *widget, gpointer parent_window, char *image_path) {
    (void) widget;
    GError *error = NULL;
    GtkBuilder *builder = gtk_builder_new();

    if (!gtk_builder_add_from_resource(builder, "/org/gtk/wihotspot/qr.glade", &error)) {
        g_warning("Failed to load qr.glade: %s", error ? error->message : "unknown error");
        g_clear_error(&error);
        g_object_unref(builder);
        return;
    }

    GtkWindow *dialog = GTK_WINDOW(gtk_builder_get_object(builder, "dialog_qr"));
    GtkPicture *qr_picture = GTK_PICTURE(gtk_builder_get_object(builder, "image_qr"));
    GtkButton *close_btn = GTK_BUTTON(gtk_builder_get_object(builder, "button_qr_close"));

    if (qr_picture != NULL && image_path != NULL) {
        gtk_picture_set_filename(qr_picture, image_path);
    }

    if (dialog != NULL) {
        if (close_btn != NULL) {
            g_signal_connect_swapped(close_btn, "clicked", G_CALLBACK(gtk_window_destroy), dialog);
        }
        if (parent_window != NULL && GTK_IS_WINDOW(parent_window)) {
            gtk_window_set_transient_for(dialog, GTK_WINDOW(parent_window));
        }
        gtk_window_set_modal(dialog, TRUE);
        gtk_window_present(dialog);
    }

    g_object_unref(builder);
}
