#include <gtk/gtk.h>

#include "c_api.h"

static void on_switch_changed(GtkSwitch *widget, GParamSpec *property, gpointer user_data) {
    (void)property;
    GtkLabel *status = GTK_LABEL(user_data);
    const gboolean enabled = gtk_switch_get_active(widget);
    if (!layoutly_set_enabled(enabled)) {
        gtk_label_set_text(status, "Не удалось сохранить настройки.");
        g_signal_handlers_block_by_func(widget, G_CALLBACK(on_switch_changed), user_data);
        gtk_switch_set_active(widget, !enabled);
        g_signal_handlers_unblock_by_func(widget, G_CALLBACK(on_switch_changed), user_data);
        return;
    }
    gtk_label_set_text(status, enabled ? "Автоисправление включено"
                                       : "Автоисправление выключено");
}

static void activate(GtkApplication *application, gpointer user_data) {
    (void)user_data;
    GtkWidget *window = gtk_application_window_new(application);
    gtk_window_set_title(GTK_WINDOW(window), "Layoutly");
    gtk_window_set_default_size(GTK_WINDOW(window), 440, 280);

    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 16);
    gtk_widget_set_margin_top(box, 24);
    gtk_widget_set_margin_bottom(box, 24);
    gtk_widget_set_margin_start(box, 24);
    gtk_widget_set_margin_end(box, 24);
    gtk_window_set_child(GTK_WINDOW(window), box);

    GtkWidget *title = gtk_label_new(NULL);
    gtk_label_set_markup(GTK_LABEL(title), "<span size='xx-large' weight='bold'>Layoutly</span>");
    gtk_widget_set_halign(title, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(box), title);

    GtkWidget *description = gtk_label_new(
        "Исправляет слова, набранные в неправильной раскладке, "
        "в текстовых полях с выбранным методом ввода Layoutly.");
    gtk_label_set_wrap(GTK_LABEL(description), TRUE);
    gtk_widget_set_halign(description, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(box), description);

    GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    GtkWidget *label = gtk_label_new("Автоисправление");
    gtk_widget_set_hexpand(label, TRUE);
    gtk_widget_set_halign(label, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(row), label);

    GtkWidget *toggle = gtk_switch_new();
    gtk_switch_set_active(GTK_SWITCH(toggle), layoutly_is_enabled());
    gtk_widget_set_valign(toggle, GTK_ALIGN_CENTER);
    gtk_box_append(GTK_BOX(row), toggle);
    gtk_box_append(GTK_BOX(box), row);

    GtkWidget *status = gtk_label_new(
        layoutly_is_enabled() ? "Автоисправление включено" : "Автоисправление выключено");
    gtk_widget_set_halign(status, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(box), status);

    GtkWidget *hint = gtk_label_new("Пример: ghbdtn → привет");
    gtk_widget_set_halign(hint, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(box), hint);

    g_signal_connect(toggle, "notify::active", G_CALLBACK(on_switch_changed), status);
    gtk_window_present(GTK_WINDOW(window));
}

int main(int argc, char **argv) {
    GtkApplication *application =
        gtk_application_new("io.github.antona7399.layoutly", G_APPLICATION_DEFAULT_FLAGS);
    g_signal_connect(application, "activate", G_CALLBACK(activate), NULL);
    const int status = g_application_run(G_APPLICATION(application), argc, argv);
    g_object_unref(application);
    return status;
}
