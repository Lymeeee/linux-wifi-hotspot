//
// Created by lakinduakash on 13/04/19.
//
/*
Copyright (c) 2019, lakinduaksh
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
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <regex.h>

#include "h_prop.h"
#include "ui.h"
#include "read_config.h"
#include "util.h"
#include "about_ui.h"
#include "qr_ui.h"

#define BUFSIZE 512
#define CMD_BUFSIZE 2304
#define AP_ENABLED "AP-ENABLED"

#define INSTALL_PATH_PREFIX "/usr/share/wihotspot"
#define ERROR_SSID_MSG "SSID must not empty"
#define ERROR_PASS_MSG "Password must contain 8 characters"
#define ERROR_CHANNEL_MSG "Invalid channel number"
#define ERROR_CHANNEL_MSG_2 "Channel must be 1-11"
#define ERROR_CHANNEL_MSG_5 "Channel must be 1-196"
#define ERROR_MAC_MSG "Invalid Mac address"
#define ERROR_GATEWAY_MSG "Invalid gateway IP address"
#define ERROR_IFACE_MSG "Please select WiFi and Internet interfaces"
#define ERROR_START_MSG "Could not start the hotspot. Run wihotspot from a terminal for details."
#define ERROR_CONFIG_MSG "Could not write the configuration file"

#define DEFAULT_GATEWAY_IP "192.168.12.1"

static GtkBuilder *builder;
static GtkWindow *window;
static GtkButton *button_create_hp;
static GtkButton *button_stop_hp;
static GtkButton *button_about;
static GtkButton *button_qr;
static GtkButton *button_refresh;

static GtkGrid *grid_devices;
static PtrToNode device_list;

static GtkEntry *entry_ssd;
static GtkEntry *entry_pass;
static GtkEntry *entry_mac;
static GtkEntry *entry_channel;
static GtkEntry *entry_gateway;
static GtkTextView *tv_mac_filter;

static GtkTextBuffer *buffer_mac_filter;

static GtkDropDown *combo_wifi;
static GtkDropDown *combo_internet;
static GtkStringList *model_wifi;
static GtkStringList *model_internet;
static gboolean wifi_selected_from_config = FALSE;
static gboolean inet_selected_from_config = FALSE;

static GtkCheckButton *rb_freq_auto;
static GtkCheckButton *rb_freq_2;
static GtkCheckButton *rb_freq_5;

static GtkCheckButton *cb_hidden;
static GtkCheckButton *cb_no_haveged;
static GtkCheckButton *cb_psk;
static GtkCheckButton *cb_gateway;
static GtkCheckButton *cb_mac;
static GtkCheckButton *cb_random_mac;
static GtkCheckButton *cb_novirt;
static GtkCheckButton *cb_channel;
static GtkCheckButton *cb_open;
static GtkCheckButton *cb_mac_filter;
static GtkCheckButton *cb_ieee80211n;
static GtkCheckButton *cb_ieee80211ac;
static GtkCheckButton *cb_ieee80211ax;

static GtkProgressBar *progress_bar;

static GtkLabel *label_status;
static GtkTextView *textview_log;
static GtkExpander *expander_log;
static GtkLabel *label_input_error;

static GtkCssProvider *provider;

static const char **iface_list;
static const char **wifi_iface_list;
static gchar *accepted_macs;
static int iface_list_length;
static int wifi_iface_list_length;
static char *running_info[3];
static guint pb_pulse_id = 0;
static ConfigValues configValues;

/* Forward declarations */
static void *run_create_hp_shell(void *cmd);
static gboolean update_progress_in_timeout(gpointer pbar);
static guint start_pb_pulse(void);
static void stop_pb_pulse(void);
static void on_create_hp_clicked(GtkWidget *widget, gpointer data);
static void *stopHp(void *pid_ptr);
static int init_config_val_input(ConfigValues *cv);
static gboolean validator(ConfigValues *cv);
static void set_error_text(const char *text);
static void show_shell_error(const char *fallback);
static void expand_log(void);
static void set_connected_devices_label(void);
static void on_refresh_clicked(GtkWidget *widget, gpointer data);
static void on_cb_open_toggle(GtkCheckButton *widget, gpointer data);
static void on_cb_mac_toggle(GtkCheckButton *widget, gpointer data);
static void on_cb_random_mac_toggle(GtkCheckButton *widget, gpointer data);
static void on_cb_channel_toggle(GtkCheckButton *widget, gpointer data);
static void on_cb_mac_filter_toggle(GtkCheckButton *widget, gpointer data);
static void on_cb_gateway_toggle(GtkCheckButton *widget, gpointer data);
static void clear_connecetd_devices_list(void);

/* Main-loop marshalling helpers for worker threads */
static gboolean set_error_text_idle(gpointer data) {
    char *msg = data;
    set_error_text(msg ? msg : "");
    g_free(msg);
    return G_SOURCE_REMOVE;
}

static void set_error_text_async(const char *text) {
    g_idle_add(set_error_text_idle, g_strdup(text ? text : ""));
}

static gboolean start_pb_pulse_idle(gpointer data) {
    (void) data;
    start_pb_pulse();
    return G_SOURCE_REMOVE;
}

static void start_pb_pulse_async(void) {
    g_idle_add(start_pb_pulse_idle, NULL);
}

static gboolean show_shell_error_idle(gpointer data) {
    char *fallback = data;
    show_shell_error(fallback);
    g_free(fallback);
    return G_SOURCE_REMOVE;
}

static void show_shell_error_async(const char *fallback) {
    g_idle_add(show_shell_error_idle, g_strdup(fallback));
}

static void *stopHp(void *pid_ptr) {
    char *pid = pid_ptr;
    if (pid != NULL) {
        startShell(build_kill_create_ap_command(pid));
        g_free(pid);
        init_running_info(NULL);
    }
    return NULL;
}

static void on_create_hp_clicked(GtkWidget *widget, gpointer data) {
    (void) widget;
    (void) data;

    if (init_config_val_input(&configValues) != 0) {
        set_error_text(ERROR_IFACE_MSG);
        return;
    }

    if (validator(&configValues) == FALSE) {
        set_error_text("Some inputs are not valid!");
        return;
    } else {
        set_error_text("");
    }

    if (startShell(build_wh_mkconfig_command(&configValues)) != 0) {
        show_shell_error(ERROR_CONFIG_MSG);
        return;
    }

    clear_log();
    gtk_label_set_label(label_status, "Starting hotspot...");
    g_thread_new("shell_create_hp", run_create_hp_shell, (void *) build_wh_from_config());
}

static void on_stop_hp_clicked(GtkWidget *widget, gpointer data) {
    (void) widget;
    (void) data;

    if (running_info[0] != NULL) {
        char *pid_copy = g_strdup(running_info[0]);
        gtk_label_set_label(label_status, "Stopping ...");
        start_pb_pulse();
        lock_all_views(TRUE);
        g_thread_new("shell2", stopHp, pid_copy);
    }
}

static void on_about_open_click(GtkWidget *widget, gpointer data) {
    show_info(widget, data);
}

static void on_qr_open_click(GtkWidget *widget, gpointer data) {
    char *image_path = generate_qr_image(configValues.ssid, "WPA", configValues.pass);
    open_qr(widget, data, image_path);
}

static void loadStyles(void) {
    provider = gtk_css_provider_new();
    gtk_css_provider_load_from_resource(provider, "/css/style.css");
    gtk_style_context_add_provider_for_display(
        gdk_display_get_default(),
        GTK_STYLE_PROVIDER(provider),
        GTK_STYLE_PROVIDER_PRIORITY_USER
    );
}

static void set_error_text(const char *text) {
    if (label_input_error != NULL) {
        gtk_label_set_label(label_input_error, text);
    }
}

/* create_ap's output is read on a worker thread, and GTK may only be touched
   from the main loop, so every log update is marshalled through g_idle_add(). */
static gboolean append_log_line_idle(gpointer data) {
    char *line = data;
    GtkTextBuffer *tb;
    GtkTextIter end;
    GtkTextMark *mark;

    if (textview_log == NULL) {
        g_free(line);
        return G_SOURCE_REMOVE;
    }

    tb = gtk_text_view_get_buffer(textview_log);
    gtk_text_buffer_get_end_iter(tb, &end);
    gtk_text_buffer_insert(tb, &end, line, -1);
    gtk_text_buffer_insert(tb, &end, "\n", -1);

    /* keep the newest line in view */
    gtk_text_buffer_get_end_iter(tb, &end);
    mark = gtk_text_buffer_create_mark(tb, NULL, &end, FALSE);
    gtk_text_view_scroll_mark_onscreen(textview_log, mark);
    gtk_text_buffer_delete_mark(tb, mark);

    g_free(line);
    return G_SOURCE_REMOVE;
}

void append_log_line(const char *line) {
    if (line == NULL)
        return;
    g_idle_add(append_log_line_idle, g_strdup(line));
}

/* Called from a GTK signal handler, i.e. already on the main loop. Clearing
   inline rather than through g_idle_add() also guarantees the reset lands
   before any line the worker thread queues after it. */
void clear_log(void) {
    if (textview_log != NULL)
        gtk_text_buffer_set_text(gtk_text_view_get_buffer(textview_log), "", -1);
}

static gboolean expand_log_idle(gpointer data) {
    (void) data;
    if (expander_log != NULL)
        gtk_expander_set_expanded(expander_log, TRUE);
    return G_SOURCE_REMOVE;
}

/* Open the log on failure: the one-line error label rarely carries enough to
   act on, and the reason is always somewhere in the output. */
static void expand_log(void) {
    g_idle_add(expand_log_idle, NULL);
}

/* Show whatever create_ap complained about, falling back to a generic hint
   when it died without a recognisable message. */
static void show_shell_error(const char *fallback) {
    const char *err = get_last_shell_error();
    set_error_text(err != NULL ? err : fallback);
    expand_log();
}

static void entry_mac_warn(GtkEditable *editable, gpointer data) {
    (void) data;
    const char *mac = gtk_editable_get_text(editable);
    if (gtk_check_button_get_active(cb_mac) == TRUE) {
        if (mac == NULL || isValidMacAddress(mac) != 1) {
            set_error_text(ERROR_MAC_MSG);
            gtk_widget_add_css_class(GTK_WIDGET(entry_mac), "entry-error");
            return;
        }
    }

    gtk_widget_remove_css_class(GTK_WIDGET(entry_mac), "entry-error");
    set_error_text("");
}

static void entry_ssid_warn(GtkEditable *editable, gpointer data) {
    (void) data;
    const char *ssid = gtk_editable_get_text(editable);

    if (ssid == NULL || strlen(ssid) < 1) {
        gtk_widget_add_css_class(GTK_WIDGET(entry_ssd), "entry-error");
        set_error_text(ERROR_SSID_MSG);
        return;
    }

    gtk_widget_remove_css_class(GTK_WIDGET(entry_ssd), "entry-error");
    set_error_text("");
}

static void entry_pass_warn(GtkEditable *editable, gpointer data) {
    (void) data;
    const char *pass = gtk_editable_get_text(editable);

    if (pass != NULL) {
        size_t len = strlen(pass);
        if (len < 8 && len > 0) {
            gtk_widget_add_css_class(GTK_WIDGET(entry_pass), "entry-error");
            set_error_text(ERROR_PASS_MSG);
            return;
        }
    }

    gtk_widget_remove_css_class(GTK_WIDGET(entry_pass), "entry-error");
    set_error_text("");
}

static void entry_channel_warn(GtkEditable *editable, gpointer data) {
    (void) data;
    const char *channel = gtk_editable_get_text(editable);

    if (gtk_check_button_get_active(cb_channel) == TRUE) {
        if (channel == NULL) {
            gtk_widget_add_css_class(GTK_WIDGET(entry_channel), "entry-error");
            set_error_text(ERROR_CHANNEL_MSG);
            return;
        }

        char *end;
        long li;
        char *c = strdup(channel);
        li = strtol(c, &end, 10);

        if (end == c || '\0' != *end) {
            free(c);
            gtk_widget_add_css_class(GTK_WIDGET(entry_channel), "entry-error");
            set_error_text(ERROR_CHANNEL_MSG);
            return;
        }
        free(c);

        if (configValues.freq == NULL) {
            if (!(li <= 196 && li > 0)) {
                gtk_widget_add_css_class(GTK_WIDGET(entry_channel), "entry-error");
                set_error_text(ERROR_CHANNEL_MSG);
                return;
            }
        } else if (strcmp(configValues.freq, "2.4") == 0) {
            if (!(li <= 11 && li > 0)) {
                gtk_widget_add_css_class(GTK_WIDGET(entry_channel), "entry-error");
                set_error_text(ERROR_CHANNEL_MSG_2);
                return;
            }
        } else if (strcmp(configValues.freq, "5") == 0) {
            if (!(li <= 196 && li > 0)) {
                gtk_widget_add_css_class(GTK_WIDGET(entry_channel), "entry-error");
                set_error_text(ERROR_CHANNEL_MSG_5);
                return;
            }
        }
    }

    gtk_widget_remove_css_class(GTK_WIDGET(entry_channel), "entry-error");
    set_error_text("");
}

static void tv_mac_filter_warn(GtkTextBuffer *buffer, gpointer data) {
    (void) buffer;
    (void) data;

    if (gtk_check_button_get_active(cb_mac_filter) == TRUE) {
        if (isValidAcceptedMacs(get_accepted_macs()) == -1) {
            gtk_widget_add_css_class(GTK_WIDGET(tv_mac_filter), "tv-mac-error");
            set_error_text(ERROR_MAC_MSG);
            return;
        }
    }

    gtk_widget_remove_css_class(GTK_WIDGET(tv_mac_filter), "tv-mac-error");
    set_error_text("");
}

static void entry_gateway_warn(GtkEditable *editable, gpointer data) {
    (void) data;
    const char *gateway = gtk_editable_get_text(editable);

    if (gtk_check_button_get_active(cb_gateway) == TRUE) {
        if (isValidIPaddress(gateway) == -1) {
            gtk_widget_add_css_class(GTK_WIDGET(entry_gateway), "entry-error");
            set_error_text(ERROR_GATEWAY_MSG);
            return;
        }
    }

    gtk_widget_remove_css_class(GTK_WIDGET(entry_gateway), "entry-error");
    set_error_text("");
}

static void update_freq_toggle(GtkCheckButton *button, gpointer data) {
    (void) button;
    (void) data;

    if (gtk_check_button_get_active(rb_freq_2))
        configValues.freq = "2.4";
    else if (gtk_check_button_get_active(rb_freq_5))
        configValues.freq = "5";
    else
        configValues.freq = NULL;
}

static void on_window_destroy(GtkWidget *widget, gpointer data) {
    (void) widget;
    (void) data;
    if (pb_pulse_id != 0) {
        g_source_remove(pb_pulse_id);
        pb_pulse_id = 0;
    }
    window = NULL;
    textview_log = NULL;
    expander_log = NULL;
    label_input_error = NULL;
    label_status = NULL;
    progress_bar = NULL;
}

static void on_activate(GtkApplication *app, gpointer user_data) {
    (void) user_data;
    GError *error = NULL;

    if (window != NULL) {
        gtk_window_present(window);
        return;
    }

    gtk_window_set_default_icon_name("wihotspot");

    builder = gtk_builder_new();
    if (!gtk_builder_add_from_resource(builder, "/org/gtk/wihotspot/wifih.ui", &error)) {
        g_critical("Failed to load UI resource: %s", error ? error->message : "unknown error");
        g_clear_error(&error);
        g_object_unref(builder);
        return;
    }

    window = GTK_WINDOW(gtk_builder_get_object(builder, "window"));
    gtk_window_set_application(window, app);
    g_signal_connect(window, "destroy", G_CALLBACK(on_window_destroy), NULL);

    button_create_hp = GTK_BUTTON(gtk_builder_get_object(builder, "button_create_hp"));
    button_stop_hp = GTK_BUTTON(gtk_builder_get_object(builder, "button_stop_hp"));
    button_about = GTK_BUTTON(gtk_builder_get_object(builder, "button_about"));
    button_qr = GTK_BUTTON(gtk_builder_get_object(builder, "button_qr"));
    button_refresh = GTK_BUTTON(gtk_builder_get_object(builder, "button_refresh"));

    grid_devices = GTK_GRID(gtk_builder_get_object(builder, "grid_devices"));

    entry_ssd = GTK_ENTRY(gtk_builder_get_object(builder, "entry_ssid"));
    entry_pass = GTK_ENTRY(gtk_builder_get_object(builder, "entry_pass"));

    entry_mac = GTK_ENTRY(gtk_builder_get_object(builder, "entry_mac"));
    entry_channel = GTK_ENTRY(gtk_builder_get_object(builder, "entry_channel"));
    entry_gateway = GTK_ENTRY(gtk_builder_get_object(builder, "entry_gateway"));

    tv_mac_filter = GTK_TEXT_VIEW(gtk_builder_get_object(builder, "tv_mac_filter"));
    buffer_mac_filter = gtk_text_view_get_buffer(tv_mac_filter);

    combo_wifi = GTK_DROP_DOWN(gtk_builder_get_object(builder, "combo_wifi"));
    combo_internet = GTK_DROP_DOWN(gtk_builder_get_object(builder, "combo_internet"));

    cb_hidden = GTK_CHECK_BUTTON(gtk_builder_get_object(builder, "cb_hidden"));
    cb_no_haveged = GTK_CHECK_BUTTON(gtk_builder_get_object(builder, "cb_no_haveged"));
    cb_psk = GTK_CHECK_BUTTON(gtk_builder_get_object(builder, "cb_psk"));
    cb_mac = GTK_CHECK_BUTTON(gtk_builder_get_object(builder, "cb_mac"));
    cb_random_mac = GTK_CHECK_BUTTON(gtk_builder_get_object(builder, "cb_random_mac"));
    cb_novirt = GTK_CHECK_BUTTON(gtk_builder_get_object(builder, "cb_novirt"));
    cb_channel = GTK_CHECK_BUTTON(gtk_builder_get_object(builder, "cb_channel"));
    cb_gateway = GTK_CHECK_BUTTON(gtk_builder_get_object(builder, "cb_gateway"));
    cb_open = GTK_CHECK_BUTTON(gtk_builder_get_object(builder, "cb_open"));
    cb_mac_filter = GTK_CHECK_BUTTON(gtk_builder_get_object(builder, "cb_mac_filter"));
    cb_ieee80211n = GTK_CHECK_BUTTON(gtk_builder_get_object(builder, "cb_ieee80211n"));
    cb_ieee80211ac = GTK_CHECK_BUTTON(gtk_builder_get_object(builder, "cb_ieee80211ac"));
    cb_ieee80211ax = GTK_CHECK_BUTTON(gtk_builder_get_object(builder, "cb_ieee80211ax"));

    rb_freq_auto = GTK_CHECK_BUTTON(gtk_builder_get_object(builder, "rb_freq_auto"));
    rb_freq_2 = GTK_CHECK_BUTTON(gtk_builder_get_object(builder, "rb_freq_2"));
    rb_freq_5 = GTK_CHECK_BUTTON(gtk_builder_get_object(builder, "rb_freq_5"));

    label_status = GTK_LABEL(gtk_builder_get_object(builder, "label_status"));
    textview_log = GTK_TEXT_VIEW(gtk_builder_get_object(builder, "textview_log"));
    expander_log = GTK_EXPANDER(gtk_builder_get_object(builder, "expander_log"));
    label_input_error = GTK_LABEL(gtk_builder_get_object(builder, "label_input_error"));

    progress_bar = GTK_PROGRESS_BAR(gtk_builder_get_object(builder, "progress_bar"));

    loadStyles();
    gtk_widget_add_css_class(GTK_WIDGET(label_input_error), "label-error");

    g_signal_connect(button_create_hp, "clicked", G_CALLBACK(on_create_hp_clicked), NULL);
    g_signal_connect(button_stop_hp, "clicked", G_CALLBACK(on_stop_hp_clicked), NULL);
    g_signal_connect(button_about, "clicked", G_CALLBACK(on_about_open_click), window);
    g_signal_connect(button_qr, "clicked", G_CALLBACK(on_qr_open_click), window);
    g_signal_connect(button_refresh, "clicked", G_CALLBACK(on_refresh_clicked), NULL);
    g_signal_connect(cb_open, "toggled", G_CALLBACK(on_cb_open_toggle), NULL);
    g_signal_connect(cb_mac, "toggled", G_CALLBACK(on_cb_mac_toggle), NULL);
    g_signal_connect(cb_random_mac, "toggled", G_CALLBACK(on_cb_random_mac_toggle), NULL);
    g_signal_connect(cb_channel, "toggled", G_CALLBACK(on_cb_channel_toggle), NULL);
    g_signal_connect(cb_mac_filter, "toggled", G_CALLBACK(on_cb_mac_filter_toggle), NULL);
    g_signal_connect(cb_gateway, "toggled", G_CALLBACK(on_cb_gateway_toggle), NULL);

    g_signal_connect(entry_mac, "changed", G_CALLBACK(entry_mac_warn), NULL);
    g_signal_connect(entry_ssd, "changed", G_CALLBACK(entry_ssid_warn), NULL);
    g_signal_connect(entry_pass, "changed", G_CALLBACK(entry_pass_warn), NULL);

    g_signal_connect(entry_channel, "changed", G_CALLBACK(entry_channel_warn), NULL);
    g_signal_connect(buffer_mac_filter, "changed", G_CALLBACK(tv_mac_filter_warn), NULL);

    g_signal_connect(entry_gateway, "changed", G_CALLBACK(entry_gateway_warn), NULL);

    g_signal_connect(rb_freq_2, "toggled", G_CALLBACK(update_freq_toggle), NULL);
    g_signal_connect(rb_freq_5, "toggled", G_CALLBACK(update_freq_toggle), NULL);
    g_signal_connect(rb_freq_auto, "toggled", G_CALLBACK(update_freq_toggle), NULL);

    start_pb_pulse();
    g_thread_new("init_running", init_running_info, NULL);

    init_interface_list();
    init_ui_from_config();
    select_default_interfaces();

    gtk_window_present(window);
    g_object_unref(builder);
    builder = NULL;
}

int initUi(int argc, char *argv[]) {
    GtkApplication *app;
    int status;

#if GLIB_CHECK_VERSION(2, 74, 0)
    app = gtk_application_new("org.gtk.wihotspot", G_APPLICATION_DEFAULT_FLAGS);
#else
    app = gtk_application_new("org.gtk.wihotspot", G_APPLICATION_FLAGS_NONE);
#endif

    g_signal_connect(app, "activate", G_CALLBACK(on_activate), NULL);
    status = g_application_run(G_APPLICATION(app), argc, argv);
    g_object_unref(app);

    return status;
}

void init_ui_from_config(void) {
    wifi_selected_from_config = FALSE;
    inet_selected_from_config = FALSE;

    if (read_config_file() == READ_CONFIG_FILE_SUCCESS) {
        configValues = *getConfigValues();
        ConfigValues *values = &configValues;

        configValues.accepted_mac_file = values->accepted_mac_file;

        if (values->ssid != NULL)
            gtk_editable_set_text(GTK_EDITABLE(entry_ssd), values->ssid);
        if (values->pass != NULL)
            gtk_editable_set_text(GTK_EDITABLE(entry_pass), values->pass);

        if (values->pass == NULL || strcmp(values->pass, "") == 0)
            // This line will trigger on_cb_open_toggle callback and disable entry_pass
            gtk_check_button_set_active(cb_open, TRUE);

        if (values->iface_wifi != NULL) {
            int idw = find_str(values->iface_wifi, wifi_iface_list, wifi_iface_list_length);
            if (idw != -1) {
                gtk_drop_down_set_selected(combo_wifi, (guint) idw);
                wifi_selected_from_config = TRUE;
            }
        }

        if (values->iface_inet != NULL) {
            int idw = find_str(values->iface_inet, iface_list, iface_list_length);
            if (idw != -1) {
                gtk_drop_down_set_selected(combo_internet, (guint) idw);
                inet_selected_from_config = TRUE;
            }
        }

        if (values->hidden != NULL && strcmp(values->hidden, "1") == 0) {
            gtk_check_button_set_active(cb_hidden, TRUE);
        }

        if (values->no_haveged != NULL && strcmp(values->no_haveged, "1") == 0) {
            gtk_check_button_set_active(cb_no_haveged, TRUE);
        }

        if (values->use_psk != NULL && strcmp(values->use_psk, "1") == 0) {
            gtk_check_button_set_active(cb_psk, TRUE);
        }

        if (values->ieee80211n != NULL && strcmp(values->ieee80211n, "1") == 0) {
            gtk_check_button_set_active(cb_ieee80211n, TRUE);
        }

        if (values->ieee80211ac != NULL && strcmp(values->ieee80211ac, "1") == 0) {
            gtk_check_button_set_active(cb_ieee80211ac, TRUE);
        }

        if (values->ieee80211ax != NULL && strcmp(values->ieee80211ax, "1") == 0) {
            gtk_check_button_set_active(cb_ieee80211ax, TRUE);
        }

        if (values->channel != NULL && strcmp(values->channel, "") != 0 && strcmp(values->channel, "default") != 0) {
            gtk_check_button_set_active(cb_channel, TRUE);
            gtk_editable_set_text(GTK_EDITABLE(entry_channel), values->channel);
        } else {
            gtk_widget_set_sensitive(GTK_WIDGET(entry_channel), FALSE);
        }

        if (values->freq != NULL && (strcmp(values->freq, "2.4") == 0 || strcmp(values->freq, "5") == 0)) {
            if (strcmp(values->freq, "2.4") == 0) {
                gtk_check_button_set_active(rb_freq_2, TRUE);
            } else {
                gtk_check_button_set_active(rb_freq_5, TRUE);
            }
        }

        if (values->mac != NULL && strcmp(values->mac, "") != 0) {
            gtk_check_button_set_active(cb_mac, TRUE);
            gtk_editable_set_text(GTK_EDITABLE(entry_mac), values->mac);
        } else {
            gtk_widget_set_sensitive(GTK_WIDGET(entry_mac), FALSE);
        }

        if (values->no_virt != NULL && strcmp(values->no_virt, "1") == 0) {
            gtk_check_button_set_active(cb_novirt, TRUE);
        }

        // Check if default ip is set as gateway
        if (values->gateway != NULL && strcmp(values->gateway, DEFAULT_GATEWAY_IP) != 0) {
            gtk_check_button_set_active(cb_gateway, TRUE);
            gtk_editable_set_text(GTK_EDITABLE(entry_gateway), values->gateway);
        } else {
            gtk_widget_set_sensitive(GTK_WIDGET(entry_gateway), FALSE);
            gtk_check_button_set_active(cb_gateway, FALSE);
            gtk_editable_set_text(GTK_EDITABLE(entry_gateway), values->gateway ? values->gateway : DEFAULT_GATEWAY_IP);
        }

        if (values->mac_filter != NULL && strcmp(values->mac_filter, "1") == 0) {
            gtk_check_button_set_active(cb_mac_filter, TRUE);
        } else {
            gtk_widget_set_sensitive(GTK_WIDGET(tv_mac_filter), FALSE);
        }

        if (values->accepted_mac_file != NULL) {
            char *macs = read_mac_filter_file(values->accepted_mac_file);
            if (macs != NULL && strlen(macs) > 0) {
                gtk_text_buffer_set_text(buffer_mac_filter, macs, (gint) strlen(macs));
            }
        }
    }
}

void init_interface_list(void) {
    iface_list_length = 0;
    wifi_iface_list_length = 0;
    iface_list = (const char **) get_interface_list(&iface_list_length);
    wifi_iface_list = (const char **) get_wifi_interface_list(&wifi_iface_list_length);

    model_internet = gtk_string_list_new(NULL);
    for (int i = 0; i < iface_list_length; i++) {
        gtk_string_list_append(model_internet, iface_list[i]);
    }
    gtk_drop_down_set_model(combo_internet, G_LIST_MODEL(model_internet));
    g_object_unref(model_internet);

    model_wifi = gtk_string_list_new(NULL);
    for (int i = 0; i < wifi_iface_list_length; i++) {
        gtk_string_list_append(model_wifi, wifi_iface_list[i]);
    }
    gtk_drop_down_set_model(combo_wifi, G_LIST_MODEL(model_wifi));
    g_object_unref(model_wifi);
}

/* The shipped config names wlan0/eth0, which exist on hardly any machine, so
   neither combo ends up selected and Create silently does nothing. Fall back
   to the interfaces this machine actually has. */
void select_default_interfaces(void) {
    if (!wifi_selected_from_config && wifi_iface_list_length > 0)
        gtk_drop_down_set_selected(combo_wifi, 0);

    if (!inet_selected_from_config && iface_list_length > 0) {
        const char *route_iface = get_default_route_interface();
        int id = -1;

        // the interface holding the default route is the one with Internet
        if (route_iface != NULL)
            id = find_str((char *) route_iface, iface_list, iface_list_length);

        // no default route: anything but loopback is a better guess than lo
        for (int i = 0; id == -1 && i < iface_list_length; i++) {
            if (strcmp(iface_list[i], "lo") != 0)
                id = i;
        }

        if (id != -1)
            gtk_drop_down_set_selected(combo_internet, (guint) id);
    }
}

void lock_all_views(gboolean set_lock) {
    if (window == NULL)
        return;

    if (set_lock) {
        gtk_editable_set_editable(GTK_EDITABLE(entry_ssd), FALSE);
        gtk_editable_set_editable(GTK_EDITABLE(entry_pass), FALSE);
        gtk_widget_set_sensitive(GTK_WIDGET(button_create_hp), FALSE);
        gtk_widget_set_sensitive(GTK_WIDGET(button_stop_hp), FALSE);
        gtk_widget_set_sensitive(GTK_WIDGET(combo_internet), FALSE);
        gtk_widget_set_sensitive(GTK_WIDGET(combo_wifi), FALSE);
        gtk_widget_set_sensitive(GTK_WIDGET(tv_mac_filter), FALSE);
    } else {
        gtk_editable_set_editable(GTK_EDITABLE(entry_ssd), TRUE);
        gtk_editable_set_editable(GTK_EDITABLE(entry_pass), TRUE);
        gtk_widget_set_sensitive(GTK_WIDGET(button_create_hp), TRUE);
        gtk_widget_set_sensitive(GTK_WIDGET(button_stop_hp), TRUE);
        gtk_widget_set_sensitive(GTK_WIDGET(combo_internet), TRUE);
        gtk_widget_set_sensitive(GTK_WIDGET(combo_wifi), TRUE);
        if (gtk_check_button_get_active(cb_mac_filter))
            gtk_widget_set_sensitive(GTK_WIDGET(tv_mac_filter), TRUE);
    }
}

void lock_running_views(gboolean set_lock) {
    if (window == NULL)
        return;

    if (set_lock) {
        gtk_editable_set_editable(GTK_EDITABLE(entry_ssd), FALSE);
        gtk_editable_set_editable(GTK_EDITABLE(entry_pass), FALSE);
        gtk_widget_set_sensitive(GTK_WIDGET(button_create_hp), FALSE);

        gtk_widget_set_sensitive(GTK_WIDGET(button_stop_hp), TRUE);
        gtk_widget_set_sensitive(GTK_WIDGET(button_qr), TRUE);

        gtk_widget_set_sensitive(GTK_WIDGET(combo_internet), FALSE);
        gtk_widget_set_sensitive(GTK_WIDGET(combo_wifi), FALSE);

        gtk_widget_set_sensitive(GTK_WIDGET(tv_mac_filter), FALSE);
    } else {
        gtk_editable_set_editable(GTK_EDITABLE(entry_ssd), TRUE);
        gtk_editable_set_editable(GTK_EDITABLE(entry_pass), TRUE);
        gtk_widget_set_sensitive(GTK_WIDGET(button_create_hp), TRUE);

        gtk_widget_set_sensitive(GTK_WIDGET(button_stop_hp), FALSE);
        gtk_widget_set_sensitive(GTK_WIDGET(button_qr), FALSE);

        gtk_widget_set_sensitive(GTK_WIDGET(combo_internet), TRUE);
        gtk_widget_set_sensitive(GTK_WIDGET(combo_wifi), TRUE);

        if (gtk_check_button_get_active(cb_mac_filter))
            gtk_widget_set_sensitive(GTK_WIDGET(tv_mac_filter), TRUE);
    }
}

static guint start_pb_pulse(void) {
    if (progress_bar == NULL)
        return 0;
    gtk_widget_set_visible(GTK_WIDGET(progress_bar), TRUE);
    if (pb_pulse_id != 0)
        g_source_remove(pb_pulse_id);
    return pb_pulse_id = g_timeout_add(100, update_progress_in_timeout, progress_bar);
}

static void stop_pb_pulse(void) {
    if (pb_pulse_id != 0) {
        g_source_remove(pb_pulse_id);
        pb_pulse_id = 0;
    }
    if (progress_bar != NULL)
        gtk_widget_set_visible(GTK_WIDGET(progress_bar), FALSE);
}

static gboolean update_progress_in_timeout(gpointer pbar) {
    if (progress_bar == NULL) {
        pb_pulse_id = 0;
        return G_SOURCE_REMOVE;
    }
    gtk_progress_bar_pulse(GTK_PROGRESS_BAR(pbar));
    return G_SOURCE_CONTINUE;
}

static void clear_running_info(void) {
    for (int i = 0; i < 3; i++) {
        g_free(running_info[i]);
        running_info[i] = NULL;
    }
}

static gboolean running_info_begin_idle(gpointer data) {
    (void) data;
    if (window == NULL)
        return G_SOURCE_REMOVE;

    clear_running_info();
    lock_all_views(TRUE);
    gtk_label_set_label(label_status, "Getting running info...");
    return G_SOURCE_REMOVE;
}

static gboolean running_info_finish_idle(gpointer data) {
    char *pid = data;

    if (window == NULL) {
        g_free(pid);
        return G_SOURCE_REMOVE;
    }

    clear_running_info();
    running_info[0] = pid;

    if (running_info[0] != NULL) {
        char a[BUFSIZE];
        snprintf(a, BUFSIZE, "Running as PID: %s", running_info[0]);
        gtk_label_set_label(label_status, a);

        lock_all_views(FALSE);
        lock_running_views(TRUE);
    } else {
        gtk_label_set_label(label_status, "Not running");
        lock_all_views(FALSE);
        lock_running_views(FALSE);
    }

    stop_pb_pulse();
    return G_SOURCE_REMOVE;
}

void *init_running_info(void *arg) {
    (void) arg;
    char *info[3] = {NULL, NULL, NULL};

    g_idle_add(running_info_begin_idle, NULL);

    get_h_running_info(info);

    char *pid_copy = info[0] != NULL ? g_strdup(info[0]) : NULL;
    for (int i = 0; i < 3; i++) {
        free(info[i]);
    }

    g_idle_add(running_info_finish_idle, pid_copy);
    return NULL;
}

static void *run_create_hp_shell(void *cmd) {
    char buf[BUFSIZE];
    char cmd_line[CMD_BUFSIZE];
    FILE *fp;

    clear_last_shell_error();

    /* create_ap reports every failure on stderr, so fold it into the pipe -
       without it a failed start leaves the user with no reason at all */
    if (is_explicit_freq_band(configValues.freq))
        snprintf(cmd_line, CMD_BUFSIZE, "{ %s --freq-band %s ; } 2>&1", (char *) cmd, configValues.freq);
    else
        snprintf(cmd_line, CMD_BUFSIZE, "{ %s ; } 2>&1", (char *) cmd);

    if ((fp = popen(cmd_line, "r")) == NULL) {
        printf("Error opening pipe!\n");
        set_error_text_async(ERROR_START_MSG);
        init_running_info(NULL);
        return NULL;
    }

    int ap_enabled = 0;

    start_pb_pulse_async();

    /* keep draining until create_ap exits: returning early would leak the
       popen() handle and can block the child on a full pipe buffer */
    while (fgets(buf, BUFSIZE, fp) != NULL) {
        buf[strcspn(buf, "\n")] = 0;
        printf("%s\n", buf);
        append_log_line(buf);
        record_shell_error_line(buf);

        if (!ap_enabled && strstr(buf, AP_ENABLED) != NULL) {
            ap_enabled = 1;
            init_running_info(NULL);
        }
    }

    if (pclose(fp)) {
        printf("Command not found or exited with error status\n");
        show_shell_error_async(ERROR_START_MSG);
        init_running_info(NULL);
        return NULL;
    }

    init_running_info(NULL);
    return NULL;
}

static gboolean validator(ConfigValues *cv) {
    if (cv->pass != NULL) {
        size_t len = strlen(cv->pass);
        if (len < 8 && len > 0) {
            return FALSE;
        }
    }

    if (cv->ssid == NULL || strlen(cv->ssid) < 1) {
        return FALSE;
    }

    if (gtk_check_button_get_active(cb_mac) == TRUE) {
        if (cv->mac == NULL || isValidMacAddress(cv->mac) != 1) {
            set_error_text(ERROR_MAC_MSG);
            gtk_widget_add_css_class(GTK_WIDGET(entry_mac), "entry-error");
            return FALSE;
        }
    }

    if (gtk_check_button_get_active(cb_channel) == TRUE) {
        if (cv->channel == NULL)
            return FALSE;

        char *end;
        long li;
        char *c = strdup(cv->channel);
        li = strtol(c, &end, 10);

        if (end == c) {
            fprintf(stderr, "%s: not a decimal number\n", c);
            free(c);
            return FALSE;
        } else if ('\0' != *end) {
            fprintf(stderr, "%s: extra characters at end of input: %s\n", c, end);
            free(c);
            return FALSE;
        }
        free(c);

        if (cv->freq == NULL) {
            if (!(li <= 196 && li > 0))
                return FALSE;
        } else if (strcmp(cv->freq, "2.4") == 0) {
            if (!(li <= 11 && li > 0))
                return FALSE;
        } else if (strcmp(cv->freq, "5") == 0) {
            if (!(li <= 196 && li > 0))
                return FALSE;
        }
    }

    if (gtk_check_button_get_active(cb_mac_filter) == TRUE) {
        if (isValidAcceptedMacs(get_accepted_macs()) == -1)
            return FALSE;
    }

    if (gtk_check_button_get_active(cb_gateway) == TRUE) {
        if (isValidIPaddress(cv->gateway) == -1)
            return FALSE;
    }

    return TRUE;
}

static int init_config_val_input(ConfigValues *cv) {
    GtkStringObject *wifi_obj = GTK_STRING_OBJECT(gtk_drop_down_get_selected_item(combo_wifi));
    GtkStringObject *inet_obj = GTK_STRING_OBJECT(gtk_drop_down_get_selected_item(combo_internet));

    if (wifi_obj != NULL && inet_obj != NULL) {
        gchar *wifi = cv->iface_wifi = g_strdup(gtk_string_object_get_string(wifi_obj));
        gchar *internet = cv->iface_inet = g_strdup(gtk_string_object_get_string(inet_obj));

        // Remove trailing new lines
        wifi[strcspn(wifi, "\n")] = 0;
        internet[strcspn(internet, "\n")] = 0;

        cv->ssid = (char *) gtk_editable_get_text(GTK_EDITABLE(entry_ssd));

        if (gtk_check_button_get_active(cb_open)) {
            cv->pass = "";
        } else {
            cv->pass = (char *) gtk_editable_get_text(GTK_EDITABLE(entry_pass));
        }

        if (gtk_check_button_get_active(rb_freq_2))
            cv->freq = "2.4";
        else if (gtk_check_button_get_active(rb_freq_5))
            cv->freq = "5";
        else
            cv->freq = NULL;

        if (gtk_check_button_get_active(cb_channel))
            cv->channel = (char *) gtk_editable_get_text(GTK_EDITABLE(entry_channel));
        else
            cv->channel = NULL;

        if (gtk_check_button_get_active(cb_gateway))
            cv->gateway = (char *) gtk_editable_get_text(GTK_EDITABLE(entry_gateway));
        else
            cv->gateway = NULL;

        if (gtk_check_button_get_active(cb_random_mac)) {
            char *new_mac = rand_mac();
            if (new_mac != NULL) {
                gtk_editable_set_text(GTK_EDITABLE(entry_mac), new_mac);
                free(new_mac);
                cv->mac = (char *) gtk_editable_get_text(GTK_EDITABLE(entry_mac));
            }
        }

        if (gtk_check_button_get_active(cb_mac))
            cv->mac = (char *) gtk_editable_get_text(GTK_EDITABLE(entry_mac));
        else
            cv->mac = NULL;

        if (gtk_check_button_get_active(cb_hidden))
            cv->hidden = "1";
        else
            cv->hidden = NULL;

        if (gtk_check_button_get_active(cb_no_haveged))
            cv->no_haveged = "1";
        else
            cv->no_haveged = NULL;

        if (gtk_check_button_get_active(cb_novirt))
            cv->no_virt = "1";
        else
            cv->no_virt = NULL;

        if (gtk_check_button_get_active(cb_psk))
            cv->use_psk = "1";
        else
            cv->use_psk = NULL;

        if (gtk_check_button_get_active(cb_ieee80211n))
            cv->ieee80211n = "1";
        else
            cv->ieee80211n = NULL;

        if (gtk_check_button_get_active(cb_ieee80211ac))
            cv->ieee80211ac = "1";
        else
            cv->ieee80211ac = NULL;

        if (gtk_check_button_get_active(cb_ieee80211ax))
            cv->ieee80211ax = "1";
        else
            cv->ieee80211ax = NULL;

        if (gtk_check_button_get_active(cb_mac_filter)) {
            cv->mac_filter = "1";
            cv->accepted_macs = get_accepted_macs();
        } else {
            cv->mac_filter = NULL;
        }

        return 0;
    } else {
        g_print("Please select Wifi and Internet interfaces\n");
        return 1;
    }
}

gchar *get_accepted_macs(void) {
    GtkTextIter start;
    GtkTextIter end;

    /* Obtain iters for the start and end of points of the buffer */
    gtk_text_buffer_get_start_iter(buffer_mac_filter, &start);
    gtk_text_buffer_get_end_iter(buffer_mac_filter, &end);
    g_free(accepted_macs);
    accepted_macs = gtk_text_buffer_get_text(buffer_mac_filter, &start, &end, TRUE);

    return accepted_macs;
}

/**
 * Clear device list
 */
static void clear_connecetd_devices_list(void) {
    GtkWidget *child;
    while ((child = gtk_widget_get_first_child(GTK_WIDGET(grid_devices))) != NULL) {
        gtk_grid_remove(grid_devices, child);
    }
}

/**
 * Set connected device list
 */
static void set_connected_devices_label(void) {
    Position tmp;
    device_list = get_connected_devices(running_info[0]); // running_info[0] PID

    clear_connecetd_devices_list();

    while (device_list != NULL && device_list->Next != NULL) {
        tmp = device_list; // Save the last one
        device_list = device_list->Next;
        char number[16];
        snprintf(number, sizeof(number), "%u", device_list->Number);
        GtkWidget *label_cd_number = gtk_label_new(number);
        GtkWidget *label_cd_hostname = gtk_label_new(device_list->HOSTNAME);
        GtkWidget *label_cd_ip = gtk_label_new(device_list->IP);
        GtkWidget *label_cd_mac = gtk_label_new(device_list->MAC);

        gtk_grid_attach(grid_devices, label_cd_number, 0, (gint) device_list->Number, 1, 1);
        gtk_grid_attach(grid_devices, label_cd_hostname, 1, (gint) device_list->Number, 1, 1);
        gtk_grid_attach(grid_devices, label_cd_ip, 2, (gint) device_list->Number, 1, 1);
        gtk_grid_attach(grid_devices, label_cd_mac, 3, (gint) device_list->Number, 1, 1);
        free(tmp); // Free the last pointer
    }
    free(device_list);
    device_list = NULL;
}

/**
 * When connected devices refresh button clicked
 */
static void on_refresh_clicked(GtkWidget *widget, gpointer data) {
    (void) widget;
    (void) data;
    if (running_info[0] != NULL) {
        set_connected_devices_label();
    } else {
        clear_connecetd_devices_list();
    }
}

/**
 * When open password is toggled, disable password entry
 */
static void on_cb_open_toggle(GtkCheckButton *widget, gpointer data) {
    (void) data;
    gtk_widget_set_sensitive(GTK_WIDGET(entry_pass), !gtk_check_button_get_active(widget));
}

/**
 * When random mac is toggled, disable set mac label and its entry.
 */
static void on_cb_random_mac_toggle(GtkCheckButton *widget, gpointer data) {
    (void) data;
    if (gtk_check_button_get_active(widget)) {
        gtk_widget_set_sensitive(GTK_WIDGET(cb_mac), FALSE);
        gtk_check_button_set_active(cb_mac, TRUE);
        gtk_widget_set_sensitive(GTK_WIDGET(entry_mac), FALSE);
    } else {
        gtk_widget_set_sensitive(GTK_WIDGET(cb_mac), TRUE);
        gtk_widget_set_sensitive(
            GTK_WIDGET(entry_mac),
            gtk_check_button_get_active(cb_mac)
        );
    }
}

/**
 * When set mac is not toggled, disable mac entry
 */
static void on_cb_mac_toggle(GtkCheckButton *widget, gpointer data) {
    (void) data;
    gtk_widget_set_sensitive(GTK_WIDGET(entry_mac), gtk_check_button_get_active(widget));
}

/**
 * When channel is not toggled, disable channel entry
 */
static void on_cb_channel_toggle(GtkCheckButton *widget, gpointer data) {
    (void) data;
    gtk_widget_set_sensitive(GTK_WIDGET(entry_channel), gtk_check_button_get_active(widget));
}

/**
 * When mac_filter button is not toggled, disable mac_filter text view
 */
static void on_cb_mac_filter_toggle(GtkCheckButton *widget, gpointer data) {
    (void) data;
    gtk_widget_set_sensitive(GTK_WIDGET(tv_mac_filter), gtk_check_button_get_active(widget));
}

/**
 * When gateway button is not toggled, disable gateway entry
 */
static void on_cb_gateway_toggle(GtkCheckButton *widget, gpointer data) {
    (void) data;
    gtk_widget_set_sensitive(GTK_WIDGET(entry_gateway), gtk_check_button_get_active(widget));
}
