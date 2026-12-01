#include <gtk/gtk.h>

#include "c_api.h"

typedef struct {
    GtkWidget *status;
    GtkDropDown *first_layout;
    GtkDropDown *second_layout;
    GtkDropDown *direction;
    GtkDropDown *first_dictionary;
    GtkDropDown *second_dictionary;
    GtkDropDown *import_locale;
    GtkDropDown *hotkey;
    GtkDropDown *hotkey_action;
    GtkDropDown *highlight_style;
    GtkEntry *dictionary_path;
    GtkEntry *highlight_color;
    GtkTextBuffer *words;
    GtkTextBuffer *exceptions;
    GtkTextBuffer *spell_text;
    GtkTextBuffer *spell_results;
    GtkTextView *spell_text_view;
    GtkPopover *spell_popover;
    int context_start;
    int context_end;
    char *context_word;
    GtkSwitch *enabled;
    GtkSwitch *undo;
    GtkSwitch *autostart;
    GtkSwitch *spell_autocorrect;
    GPtrArray *layout_ids;
    GPtrArray *dictionary_locales;
} AppState;

static void free_app_state(gpointer data) {
    AppState *state = data;
    g_ptr_array_unref(state->layout_ids);
    g_ptr_array_unref(state->dictionary_locales);
    g_free(state->context_word);
    g_free(state);
}

static void set_status(AppState *state, const char *message) {
    gtk_label_set_text(GTK_LABEL(state->status), message);
}

static GtkWidget *make_label(const char *text, const char *class_name) {
    GtkWidget *label = gtk_label_new(text);
    gtk_widget_set_halign(label, GTK_ALIGN_START);
    if (class_name)
        gtk_widget_add_css_class(label, class_name);
    return label;
}

static void append_heading(GtkBox *box, const char *text) {
    gtk_box_append(box, make_label(text, "heading"));
}

static GtkWidget *make_text_view(GtkTextBuffer **buffer) {
    GtkWidget *view = gtk_text_view_new();
    gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(view), GTK_WRAP_WORD_CHAR);
    gtk_text_view_set_top_margin(GTK_TEXT_VIEW(view), 8);
    gtk_text_view_set_bottom_margin(GTK_TEXT_VIEW(view), 8);
    gtk_text_view_set_left_margin(GTK_TEXT_VIEW(view), 8);
    gtk_text_view_set_right_margin(GTK_TEXT_VIEW(view), 8);
    *buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(view));
    return view;
}

static void on_enabled_changed(GObject *object, GParamSpec *property, gpointer user_data) {
    (void)property;
    AppState *state = user_data;
    const gboolean enabled = gtk_switch_get_active(GTK_SWITCH(object));
    if (!layoutly_set_enabled(enabled)) {
        set_status(state, "Не удалось сохранить настройки.");
        g_signal_handlers_block_by_func(object, G_CALLBACK(on_enabled_changed), user_data);
        gtk_switch_set_active(GTK_SWITCH(object), !enabled);
        g_signal_handlers_unblock_by_func(object, G_CALLBACK(on_enabled_changed), user_data);
    } else {
        set_status(state, enabled ? "Автоисправление включено"
                                  : "Автоисправление выключено");
    }
}

static guint find_layout(AppState *state, const char *layout) {
    for (guint i = 0; i < state->layout_ids->len; ++i) {
        if (g_strcmp0(g_ptr_array_index(state->layout_ids, i), layout) == 0)
            return i;
    }
    return GTK_INVALID_LIST_POSITION;
}

static void on_layout_changed(GObject *object, GParamSpec *property, gpointer user_data) {
    (void)object;
    (void)property;
    AppState *state = user_data;
    const guint first = gtk_drop_down_get_selected(state->first_layout);
    const guint second = gtk_drop_down_get_selected(state->second_layout);
    if (first == GTK_INVALID_LIST_POSITION || second == GTK_INVALID_LIST_POSITION ||
        first == second)
        return;
    if (!layoutly_set_layout_pair(g_ptr_array_index(state->layout_ids, first),
                                  g_ptr_array_index(state->layout_ids, second)))
        set_status(state, "Не удалось сохранить пару системных раскладок.");
    else
        set_status(state, "Пара раскладок сохранена.");
}

static void on_direction_changed(GObject *object, GParamSpec *property, gpointer user_data) {
    (void)property;
    AppState *state = user_data;
    if (!layoutly_set_direction(
            (int)gtk_drop_down_get_selected(GTK_DROP_DOWN(object))))
        set_status(state, "Не удалось сохранить направление исправления.");
}

static void on_save_dictionaries(GtkButton *button, gpointer user_data) {
    (void)button;
    AppState *state = user_data;
    GtkTextIter start, end;
    gtk_text_buffer_get_bounds(state->words, &start, &end);
    char *words = gtk_text_buffer_get_text(state->words, &start, &end, FALSE);
    gtk_text_buffer_get_bounds(state->exceptions, &start, &end);
    char *exceptions = gtk_text_buffer_get_text(state->exceptions, &start, &end, FALSE);
    if (!layoutly_set_word_lists(words, exceptions))
        set_status(state, "Не удалось сохранить словари.");
    else
        set_status(state, "Словари сохранены.");
    g_free(words);
    g_free(exceptions);
}

static guint find_dictionary(AppState *state, const char *locale) {
    for (guint i = 0; i < state->dictionary_locales->len; ++i) {
        if (g_strcmp0(g_ptr_array_index(state->dictionary_locales, i), locale) == 0)
            return i;
    }
    return GTK_INVALID_LIST_POSITION;
}

static void on_dictionary_changed(GObject *object, GParamSpec *property,
                                 gpointer user_data) {
    (void)object;
    (void)property;
    AppState *state = user_data;
    const guint first = gtk_drop_down_get_selected(state->first_dictionary);
    const guint second = gtk_drop_down_get_selected(state->second_dictionary);
    if (first == GTK_INVALID_LIST_POSITION || second == GTK_INVALID_LIST_POSITION)
        return;
    if (!layoutly_set_dictionary_pair(g_ptr_array_index(state->dictionary_locales, first),
                                      g_ptr_array_index(state->dictionary_locales, second)))
        set_status(state, "Не удалось сохранить выбранные словари.");
    else
        set_status(state, "Пара орфографических словарей сохранена.");
}

static void on_spell_autocorrect_changed(GObject *object, GParamSpec *property,
                                         gpointer user_data) {
    (void)property;
    AppState *state = user_data;
    const gboolean enabled = gtk_switch_get_active(GTK_SWITCH(object));
    if (!layoutly_set_spell_autocorrect(enabled)) {
        set_status(state, "Не удалось сохранить настройку автокоррекции орфографии.");
        g_signal_handlers_block_by_func(object,
                                        G_CALLBACK(on_spell_autocorrect_changed), user_data);
        gtk_switch_set_active(GTK_SWITCH(object), !enabled);
        g_signal_handlers_unblock_by_func(object,
                                          G_CALLBACK(on_spell_autocorrect_changed), user_data);
    }
}

static void on_hotkey_changed(GObject *object, GParamSpec *property,
                              gpointer user_data) {
    (void)object;
    (void)property;
    AppState *state = user_data;
    static const char *shortcuts[] = {
        "Ctrl+Shift+Space", "Ctrl+Alt+Space", "Alt+Shift+Space"
    };
    const guint shortcut = gtk_drop_down_get_selected(state->hotkey);
    const guint action = gtk_drop_down_get_selected(state->hotkey_action);
    if (shortcut >= G_N_ELEMENTS(shortcuts) || action > 1)
        return;
    if (!layoutly_set_hotkey(shortcuts[shortcut], (int)action))
        set_status(state, "Не удалось сохранить комбинацию клавиш.");
}

static void on_highlight_changed(GObject *object, GParamSpec *property,
                                 gpointer user_data) {
    (void)object;
    (void)property;
    AppState *state = user_data;
    const char *color = gtk_editable_get_text(GTK_EDITABLE(state->highlight_color));
    const int style = (int)gtk_drop_down_get_selected(state->highlight_style);
    if (!layoutly_set_spell_highlight(color, style))
        set_status(state, "Цвет должен быть в формате #RRGGBB.");
}

static void apply_error_tags(AppState *state, const char *text, const char *json) {
    GtkTextIter start, end;
    gtk_text_buffer_get_bounds(state->spell_text, &start, &end);
    gtk_text_buffer_remove_tag_by_name(state->spell_text, "spell-error", &start, &end);

    char color[32] = {};
    int style = 0;
    if (!layoutly_get_spell_highlight(color, sizeof(color), &style))
        return;
    GdkRGBA rgba;
    if (!gdk_rgba_parse(&rgba, color))
        return;
    GtkTextTagTable *table = gtk_text_buffer_get_tag_table(state->spell_text);
    GtkTextTag *tag = gtk_text_tag_table_lookup(table, "spell-error");
    if (!tag) {
        tag = gtk_text_buffer_create_tag(state->spell_text, "spell-error", NULL);
    }
    g_object_set(tag,
        "underline", style == 0 ? PANGO_UNDERLINE_ERROR : PANGO_UNDERLINE_SINGLE,
        "underline-rgba", &rgba,
        "foreground-rgba", &rgba,
        NULL);

    GError *error = NULL;
    GRegex *regex = g_regex_new("\"word\":\"([^\"]+)\"", 0, 0, &error);
    if (!regex) {
        if (error)
            g_error_free(error);
        return;
    }
    GMatchInfo *match = NULL;
    g_regex_match(regex, json, 0, &match);
    const char *cursor = text;
    while (g_match_info_matches(match)) {
        char *word = g_match_info_fetch(match, 1);
        const char *position = strstr(cursor, word);
        if (position) {
            const int begin = (int)g_utf8_pointer_to_offset(text, position);
            const int finish = begin + (int)g_utf8_strlen(word, -1);
            GtkTextIter word_start, word_end;
            gtk_text_buffer_get_iter_at_offset(state->spell_text, &word_start, begin);
            gtk_text_buffer_get_iter_at_offset(state->spell_text, &word_end, finish);
            gtk_text_buffer_apply_tag(state->spell_text, tag, &word_start, &word_end);
            cursor = position + strlen(word);
        }
        g_free(word);
        if (!g_match_info_next(match, &error))
            break;
    }
    if (error)
        g_error_free(error);
    g_match_info_free(match);
    g_regex_unref(regex);
}

static char *format_spell_results(const char *json) {
    GString *formatted = g_string_new(NULL);
    GError *error = NULL;
    GRegex *issue_regex = g_regex_new(
        "\"word\":\"([^\"]+)\".*?\"suggestions\":\\[([^\\]]*)\\]",
        G_REGEX_OPTIMIZE, 0, &error);
    if (!issue_regex) {
        if (error)
            g_error_free(error);
        g_string_free(formatted, TRUE);
        return g_strdup("Не удалось разобрать результаты проверки.");
    }

    GMatchInfo *issues = NULL;
    g_regex_match(issue_regex, json, 0, &issues);
    while (g_match_info_matches(issues)) {
        char *word = g_match_info_fetch(issues, 1);
        char *suggestions = g_match_info_fetch(issues, 2);
        if (formatted->len)
            g_string_append_c(formatted, '\n');
        g_string_append_printf(formatted, "%s → ", word);

        GRegex *suggestion_regex = g_regex_new("\"([^\"]+)\"", 0, 0, NULL);
        GMatchInfo *matches = NULL;
        g_regex_match(suggestion_regex, suggestions, 0, &matches);
        gboolean has_suggestion = FALSE;
        while (g_match_info_matches(matches)) {
            char *suggestion = g_match_info_fetch(matches, 1);
            if (has_suggestion)
                g_string_append(formatted, ", ");
            g_string_append(formatted, suggestion);
            has_suggestion = TRUE;
            g_free(suggestion);
            if (!g_match_info_next(matches, NULL))
                break;
        }
        if (!has_suggestion)
            g_string_append(formatted, "нет вариантов");
        g_match_info_free(matches);
        g_regex_unref(suggestion_regex);
        g_free(word);
        g_free(suggestions);
        if (!g_match_info_next(issues, &error))
            break;
    }
    if (error)
        g_error_free(error);
    g_match_info_free(issues);
    g_regex_unref(issue_regex);
    if (!formatted->len)
        g_string_append(formatted, "Ошибок не найдено.");
    return g_string_free(formatted, FALSE);
}

static void on_check_spelling(GtkButton *button, gpointer user_data) {
    (void)button;
    AppState *state = user_data;
    GtkTextIter start, end;
    gtk_text_buffer_get_bounds(state->spell_text, &start, &end);
    char *text = gtk_text_buffer_get_text(state->spell_text, &start, &end, FALSE);
    char first[128] = {};
    char second[128] = {};
    char output[32768] = {};
    int ok = layoutly_get_dictionary_pair(first, sizeof(first), second, sizeof(second)) &&
             layoutly_spellcheck_text(text, first, second, 0, output, sizeof(output));
    if (!ok) {
        set_status(state, "Словари не найдены: установите их или импортируйте .dic/.aff.");
        g_free(text);
        return;
    }
    apply_error_tags(state, text, output);
    char *formatted = format_spell_results(output);
    gtk_text_buffer_set_text(state->spell_results, formatted, -1);
    g_free(formatted);
    set_status(state, "Проверка орфографии завершена.");
    g_free(text);
}

static void on_replace_context_word(GtkButton *button, gpointer user_data) {
    AppState *state = user_data;
    GtkTextIter start, end;
    gtk_text_buffer_get_iter_at_offset(state->spell_text, &start, state->context_start);
    gtk_text_buffer_get_iter_at_offset(state->spell_text, &end, state->context_end);
    gtk_text_buffer_delete(state->spell_text, &start, &end);
    gtk_text_buffer_insert(state->spell_text, &start,
                           gtk_button_get_label(button), -1);
    gtk_popover_popdown(state->spell_popover);
    on_check_spelling(NULL, state);
}

static void on_add_context_word(GtkButton *button, gpointer user_data) {
    (void)button;
    AppState *state = user_data;
    if (!state->context_word || !*state->context_word)
        return;
    GtkTextIter end;
    gtk_text_buffer_get_end_iter(state->words, &end);
    if (gtk_text_buffer_get_char_count(state->words) > 0)
        gtk_text_buffer_insert(state->words, &end, "\n", 1);
    gtk_text_buffer_insert(state->words, &end, state->context_word, -1);
    on_save_dictionaries(NULL, state);
    gtk_popover_popdown(state->spell_popover);
}

static void add_suggestion_buttons(GtkWidget *box, const char *json,
                                   AppState *state) {
    GError *error = NULL;
    GRegex *regex = g_regex_new("\"suggestions\":\\[([^\\]]*)\\]", 0, 0, &error);
    if (!regex) {
        if (error)
            g_error_free(error);
        return;
    }
    GMatchInfo *issue = NULL;
    g_regex_match(regex, json, 0, &issue);
    if (!g_match_info_matches(issue)) {
        g_match_info_free(issue);
        g_regex_unref(regex);
        return;
    }
    char *suggestions = g_match_info_fetch(issue, 1);
    GRegex *word_regex = g_regex_new("\"([^\"]+)\"", 0, 0, NULL);
    GMatchInfo *words = NULL;
    g_regex_match(word_regex, suggestions, 0, &words);
    while (g_match_info_matches(words)) {
        char *suggestion = g_match_info_fetch(words, 1);
        GtkWidget *button = gtk_button_new_with_label(suggestion);
        gtk_box_append(GTK_BOX(box), button);
        g_signal_connect(button, "clicked",
                         G_CALLBACK(on_replace_context_word), state);
        g_free(suggestion);
        if (!g_match_info_next(words, NULL))
            break;
    }
    g_match_info_free(words);
    g_regex_unref(word_regex);
    g_free(suggestions);
    g_match_info_free(issue);
    g_regex_unref(regex);
}

static void on_spell_context_pressed(GtkGestureClick *gesture, int presses,
                                    double x, double y, gpointer user_data) {
    (void)presses;
    AppState *state = user_data;
    GtkTextIter word_iter;
    if (!gtk_text_view_get_iter_at_location(state->spell_text_view, &word_iter,
                                            (int)x, (int)y) ||
        !gtk_text_iter_inside_word(&word_iter))
        return;
    GtkTextIter start = word_iter;
    GtkTextIter end = word_iter;
    gtk_text_iter_backward_word_start(&start);
    gtk_text_iter_forward_word_end(&end);
    state->context_start = gtk_text_iter_get_offset(&start);
    state->context_end = gtk_text_iter_get_offset(&end);
    g_free(state->context_word);
    state->context_word = gtk_text_buffer_get_text(
        state->spell_text, &start, &end, FALSE);

    if (!state->spell_popover) {
        state->spell_popover = GTK_POPOVER(gtk_popover_new());
        gtk_widget_set_parent(GTK_WIDGET(state->spell_popover),
                              GTK_WIDGET(state->spell_text_view));
        gtk_popover_set_autohide(state->spell_popover, TRUE);
    }
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    char first[128] = {};
    char second[128] = {};
    char output[4096] = {};
    if (layoutly_get_dictionary_pair(first, sizeof(first), second, sizeof(second)) &&
        layoutly_spellcheck_text(state->context_word, first, second, 0,
                                 output, sizeof(output)))
        add_suggestion_buttons(box, output, state);

    GtkWidget *add_word = gtk_button_new_with_label("Добавить в личный словарь");
    gtk_box_append(GTK_BOX(box), add_word);
    g_signal_connect(add_word, "clicked",
                     G_CALLBACK(on_add_context_word), state);
    gtk_popover_set_child(state->spell_popover, box);
    GdkRectangle pointing_to = {(int)x, (int)y, 1, 1};
    gtk_popover_set_pointing_to(state->spell_popover, &pointing_to);
    gtk_popover_popup(state->spell_popover);
    gtk_gesture_set_state(GTK_GESTURE(gesture), GTK_EVENT_SEQUENCE_CLAIMED);
}

static void on_apply_spelling(GtkButton *button, gpointer user_data) {
    (void)button;
    AppState *state = user_data;
    GtkTextIter start, end;
    gtk_text_buffer_get_bounds(state->spell_text, &start, &end);
    char *text = gtk_text_buffer_get_text(state->spell_text, &start, &end, FALSE);
    char first[128] = {};
    char second[128] = {};
    char output[32768] = {};
    int ok = layoutly_get_dictionary_pair(first, sizeof(first), second, sizeof(second)) &&
             layoutly_spellcheck_text(text, first, second, 1, output, sizeof(output));
    if (!ok) {
        set_status(state, "Не удалось применить варианты. Проверьте установку словарей.");
    } else {
        gtk_text_buffer_set_text(state->spell_text, output, -1);
        gtk_text_buffer_set_text(state->spell_results, "Варианты применены.", -1);
        set_status(state, "Орфография исправлена по первым предложениям словарей.");
    }
    g_free(text);
}

static void on_import_dictionary(GtkButton *button, gpointer user_data) {
    (void)button;
    AppState *state = user_data;
    const guint locale = gtk_drop_down_get_selected(state->import_locale);
    if (locale >= state->dictionary_locales->len ||
        !layoutly_import_dictionary(
            g_ptr_array_index(state->dictionary_locales, locale),
            gtk_editable_get_text(GTK_EDITABLE(state->dictionary_path)))) {
        set_status(state, "Не удалось импортировать .dic/.aff. Проверьте путь и формат.");
    } else {
        set_status(state, "Словарь импортирован.");
        gtk_editable_set_text(GTK_EDITABLE(state->dictionary_path), "");
    }
}

static void on_dictionary_install_finished(GObject *source, GAsyncResult *result,
                                           gpointer user_data) {
    GtkWindow *window = GTK_WINDOW(user_data);
    AppState *state = g_object_get_data(G_OBJECT(window), "layoutly-state");
    GError *error = NULL;
    if (g_subprocess_wait_check_finish(G_SUBPROCESS(source), result, &error)) {
        set_status(state, "Системные словари установлены.");
    } else {
        set_status(state, error ? error->message : "Установка словарей завершилась ошибкой.");
        if (error)
            g_error_free(error);
    }
    g_object_unref(window);
}

static void on_install_dictionaries(GtkButton *button, gpointer user_data) {
    (void)button;
    AppState *state = user_data;
    char first[128] = {};
    char second[128] = {};
    char packages[512] = {};
    if (!layoutly_get_dictionary_pair(first, sizeof(first), second, sizeof(second)) ||
        !layoutly_get_dictionary_packages(first, second, packages, sizeof(packages))) {
        set_status(state, "Не удалось определить пакеты словарей для раскладок.");
        return;
    }
    char **names = g_strsplit(packages, "\n", -1);
    if (!names[0] || !*names[0]) {
        set_status(state, "Выбранные словари уже установлены.");
        g_strfreev(names);
        return;
    }
    char *pkexec = g_find_program_in_path("pkexec");
    if (!pkexec) {
        set_status(state, "Для установки системных словарей нужен polkit.");
        g_strfreev(names);
        return;
    }

    GPtrArray *arguments = g_ptr_array_new();
    g_ptr_array_add(arguments, pkexec);
    g_ptr_array_add(arguments, "/usr/bin/pacman");
    g_ptr_array_add(arguments, "-S");
    g_ptr_array_add(arguments, "--needed");
    g_ptr_array_add(arguments, "--noconfirm");
    for (guint i = 0; names[i] && *names[i]; ++i)
        g_ptr_array_add(arguments, names[i]);
    g_ptr_array_add(arguments, NULL);

    GError *error = NULL;
    GSubprocess *process = g_subprocess_newv(
        (const gchar *const *)arguments->pdata,
        G_SUBPROCESS_FLAGS_NONE, &error);
    if (!process) {
        set_status(state, error ? error->message : "Не удалось запустить установщик.");
        if (error)
            g_error_free(error);
    } else {
        GtkWindow *window = GTK_WINDOW(gtk_widget_get_root(GTK_WIDGET(state->status)));
        set_status(state, "Идёт установка словарей...");
        g_subprocess_wait_check_async(process, NULL, on_dictionary_install_finished,
                                      g_object_ref(window));
        g_object_unref(process);
    }
    g_ptr_array_unref(arguments);
    g_free(pkexec);
    g_strfreev(names);
}

static void on_undo_changed(GObject *object, GParamSpec *property, gpointer user_data) {
    (void)property;
    AppState *state = user_data;
    const gboolean enabled = gtk_switch_get_active(GTK_SWITCH(object));
    if (!layoutly_set_undo_enabled(enabled)) {
        set_status(state, "Не удалось сохранить настройку отмены.");
        g_signal_handlers_block_by_func(object, G_CALLBACK(on_undo_changed), user_data);
        gtk_switch_set_active(GTK_SWITCH(object), !enabled);
        g_signal_handlers_unblock_by_func(object, G_CALLBACK(on_undo_changed), user_data);
    }
}

static void on_autostart_changed(GObject *object, GParamSpec *property, gpointer user_data) {
    (void)property;
    AppState *state = user_data;
    const gboolean enabled = gtk_switch_get_active(GTK_SWITCH(object));
    if (!layoutly_set_autostart(enabled)) {
        set_status(state, "Не удалось настроить автозапуск для этого окружения.");
        g_signal_handlers_block_by_func(object, G_CALLBACK(on_autostart_changed), user_data);
        gtk_switch_set_active(GTK_SWITCH(object), !enabled);
        g_signal_handlers_unblock_by_func(object, G_CALLBACK(on_autostart_changed), user_data);
    } else {
        set_status(state, enabled ? "AutoEdit будет запускаться в панели и выбираться при входе."
                                  : "Автовыбор при входе выключен.");
    }
}

static void add_switch_row(GtkBox *box, const char *label, GtkSwitch **switch_widget,
                           gboolean active, GCallback callback, AppState *state) {
    GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    GtkWidget *text = gtk_label_new(label);
    gtk_widget_set_hexpand(text, TRUE);
    gtk_widget_set_halign(text, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(row), text);
    *switch_widget = GTK_SWITCH(gtk_switch_new());
    gtk_switch_set_active(*switch_widget, active);
    gtk_widget_set_valign(GTK_WIDGET(*switch_widget), GTK_ALIGN_CENTER);
    gtk_box_append(GTK_BOX(row), GTK_WIDGET(*switch_widget));
    gtk_box_append(box, row);
    g_signal_connect(*switch_widget, "notify::active", callback, state);
}

static void activate(GtkApplication *application, gpointer user_data) {
    (void)user_data;
    GtkWidget *window = gtk_application_window_new(application);
    gtk_window_set_title(GTK_WINDOW(window), "AutoEdit — GNOME");
    gtk_window_set_default_size(GTK_WINDOW(window), 560, 800);

    AppState *state = g_new0(AppState, 1);
    state->layout_ids = g_ptr_array_new_with_free_func(g_free);
    state->dictionary_locales = g_ptr_array_new_with_free_func(g_free);
    g_object_set_data_full(G_OBJECT(window), "layoutly-state", state, free_app_state);

    GtkWidget *scroll = gtk_scrolled_window_new();
    gtk_window_set_child(GTK_WINDOW(window), scroll);
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 14);
    gtk_widget_set_margin_top(box, 24);
    gtk_widget_set_margin_bottom(box, 24);
    gtk_widget_set_margin_start(box, 24);
    gtk_widget_set_margin_end(box, 24);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll), box);

    gtk_box_append(GTK_BOX(box), make_label("AutoEdit", "title-1"));
    GtkWidget *description = make_label(
        "Исправляет слова по раскладкам, настроенным в GNOME. "
        "Ввод обрабатывается локально.", NULL);
    gtk_label_set_wrap(GTK_LABEL(description), TRUE);
    gtk_box_append(GTK_BOX(box), description);

    add_switch_row(GTK_BOX(box), "Автоисправление", &state->enabled,
                   layoutly_is_enabled(), G_CALLBACK(on_enabled_changed), state);

    append_heading(GTK_BOX(box), "Системные раскладки");
    char layout_text[8192] = {};
    char first[128] = {};
    char second[128] = {};
    if (layoutly_get_layouts(layout_text, sizeof(layout_text))) {
        char **entries = g_strsplit(layout_text, "\n", -1);
        GtkStringList *labels = gtk_string_list_new(NULL);
        for (guint i = 0; entries[i]; ++i) {
            if (!*entries[i])
                continue;
            char **parts = g_strsplit(entries[i], "\t", 2);
            if (parts[0] && parts[1]) {
                g_ptr_array_add(state->layout_ids, g_strdup(parts[0]));
                gtk_string_list_append(labels, parts[1]);
            }
            g_strfreev(parts);
        }
        g_strfreev(entries);

        GtkWidget *pair = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
        state->first_layout = GTK_DROP_DOWN(
            gtk_drop_down_new(G_LIST_MODEL(g_object_ref(labels)), NULL));
        state->second_layout = GTK_DROP_DOWN(
            gtk_drop_down_new(G_LIST_MODEL(labels), NULL));
        gtk_widget_set_hexpand(GTK_WIDGET(state->first_layout), TRUE);
        gtk_widget_set_hexpand(GTK_WIDGET(state->second_layout), TRUE);
        if (layoutly_get_layout_pair(first, sizeof(first), second, sizeof(second))) {
            gtk_drop_down_set_selected(state->first_layout, find_layout(state, first));
            gtk_drop_down_set_selected(state->second_layout, find_layout(state, second));
        }
        gtk_box_append(GTK_BOX(pair), GTK_WIDGET(state->first_layout));
        gtk_box_append(GTK_BOX(pair), make_label("↔", NULL));
        gtk_box_append(GTK_BOX(pair), GTK_WIDGET(state->second_layout));
        gtk_box_append(GTK_BOX(box), pair);
        gtk_widget_set_sensitive(pair, state->layout_ids->len > 1);
        g_signal_connect(state->first_layout, "notify::selected",
                         G_CALLBACK(on_layout_changed), state);
        g_signal_connect(state->second_layout, "notify::selected",
                         G_CALLBACK(on_layout_changed), state);
    }

    const char *directions[] = {
        "Исправлять в обоих направлениях",
        "Только первая → вторая",
        "Только вторая → первая",
        NULL
    };
    append_heading(GTK_BOX(box), "Направление исправления");
    state->direction = GTK_DROP_DOWN(gtk_drop_down_new_from_strings(directions));
    gtk_drop_down_set_selected(state->direction, layoutly_get_direction());
    gtk_box_append(GTK_BOX(box), GTK_WIDGET(state->direction));
    g_signal_connect(state->direction, "notify::selected",
                     G_CALLBACK(on_direction_changed), state);

    append_heading(GTK_BOX(box), "Пользовательские слова");
    gtk_box_append(GTK_BOX(box), make_label(
        "Слова по одному на строку; они считаются допустимыми в словаре.", NULL));
    GtkWidget *words_view = make_text_view(&state->words);
    GtkWidget *words_scroll = gtk_scrolled_window_new();
    gtk_widget_set_size_request(words_scroll, -1, 100);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(words_scroll), words_view);
    gtk_box_append(GTK_BOX(box), words_scroll);

    append_heading(GTK_BOX(box), "Исключения");
    gtk_box_append(GTK_BOX(box), make_label(
        "Эти слова AutoEdit никогда не будет менять.", NULL));
    GtkWidget *exceptions_view = make_text_view(&state->exceptions);
    GtkWidget *exceptions_scroll = gtk_scrolled_window_new();
    gtk_widget_set_size_request(exceptions_scroll, -1, 90);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(exceptions_scroll), exceptions_view);
    gtk_box_append(GTK_BOX(box), exceptions_scroll);

    char words[8192] = {};
    char exceptions[8192] = {};
    if (layoutly_get_word_lists(words, sizeof(words), exceptions, sizeof(exceptions))) {
        gtk_text_buffer_set_text(state->words, words, -1);
        gtk_text_buffer_set_text(state->exceptions, exceptions, -1);
    }
    GtkWidget *save = gtk_button_new_with_label("Сохранить словари");
    gtk_box_append(GTK_BOX(box), save);
    g_signal_connect(save, "clicked", G_CALLBACK(on_save_dictionaries), state);

    append_heading(GTK_BOX(box), "Орфографические словари");
    gtk_box_append(GTK_BOX(box), make_label(
        "Можно установить словари Arch или импортировать пару Hunspell .dic/.aff.", NULL));
    char supported[1024] = {};
    char first_dictionary[128] = {};
    char second_dictionary[128] = {};
    GtkStringList *dictionary_labels = gtk_string_list_new(NULL);
    if (layoutly_get_supported_dictionaries(supported, sizeof(supported))) {
        char **locales = g_strsplit(supported, "\n", -1);
        for (guint i = 0; locales[i]; ++i) {
            if (!*locales[i])
                continue;
            g_ptr_array_add(state->dictionary_locales, g_strdup(locales[i]));
            gtk_string_list_append(dictionary_labels, locales[i]);
        }
        g_strfreev(locales);
    }
    GtkWidget *dictionary_pair = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    state->first_dictionary = GTK_DROP_DOWN(
        gtk_drop_down_new(G_LIST_MODEL(g_object_ref(dictionary_labels)), NULL));
    state->second_dictionary = GTK_DROP_DOWN(
        gtk_drop_down_new(G_LIST_MODEL(g_object_ref(dictionary_labels)), NULL));
    state->import_locale = GTK_DROP_DOWN(
        gtk_drop_down_new(G_LIST_MODEL(dictionary_labels), NULL));
    gtk_widget_set_hexpand(GTK_WIDGET(state->first_dictionary), TRUE);
    gtk_widget_set_hexpand(GTK_WIDGET(state->second_dictionary), TRUE);
    if (layoutly_get_dictionary_pair(first_dictionary, sizeof(first_dictionary),
                                     second_dictionary, sizeof(second_dictionary))) {
        gtk_drop_down_set_selected(state->first_dictionary,
                                   find_dictionary(state, first_dictionary));
        gtk_drop_down_set_selected(state->second_dictionary,
                                   find_dictionary(state, second_dictionary));
        gtk_drop_down_set_selected(state->import_locale,
                                   find_dictionary(state, first_dictionary));
    }
    gtk_box_append(GTK_BOX(dictionary_pair), GTK_WIDGET(state->first_dictionary));
    gtk_box_append(GTK_BOX(dictionary_pair), make_label("↔", NULL));
    gtk_box_append(GTK_BOX(dictionary_pair), GTK_WIDGET(state->second_dictionary));
    gtk_box_append(GTK_BOX(box), dictionary_pair);
    g_signal_connect(state->first_dictionary, "notify::selected",
                     G_CALLBACK(on_dictionary_changed), state);
    g_signal_connect(state->second_dictionary, "notify::selected",
                     G_CALLBACK(on_dictionary_changed), state);

    GtkWidget *install_button = gtk_button_new_with_label("Установить словари Arch");
    gtk_box_append(GTK_BOX(box), install_button);
    g_signal_connect(install_button, "clicked",
                     G_CALLBACK(on_install_dictionaries), state);

    GtkWidget *import_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *dictionary_path = gtk_entry_new();
    state->dictionary_path = GTK_ENTRY(dictionary_path);
    gtk_entry_set_placeholder_text(state->dictionary_path,
                                   "Путь к .dic (рядом должен быть .aff)");
    gtk_widget_set_hexpand(dictionary_path, TRUE);
    GtkWidget *import_button = gtk_button_new_with_label("Импорт");
    gtk_box_append(GTK_BOX(import_row), GTK_WIDGET(state->import_locale));
    gtk_box_append(GTK_BOX(import_row), dictionary_path);
    gtk_box_append(GTK_BOX(import_row), import_button);
    gtk_box_append(GTK_BOX(box), import_row);
    g_signal_connect(import_button, "clicked",
                     G_CALLBACK(on_import_dictionary), state);

    append_heading(GTK_BOX(box), "Проверка орфографии");
    GtkWidget *spell_view = make_text_view(&state->spell_text);
    state->spell_text_view = GTK_TEXT_VIEW(spell_view);
    GtkGesture *spell_gesture = gtk_gesture_click_new();
    gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(spell_gesture),
                                 GDK_BUTTON_SECONDARY);
    gtk_event_controller_set_propagation_phase(
        GTK_EVENT_CONTROLLER(spell_gesture), GTK_PHASE_CAPTURE);
    g_signal_connect(spell_gesture, "pressed",
                     G_CALLBACK(on_spell_context_pressed), state);
    gtk_widget_add_controller(spell_view, GTK_EVENT_CONTROLLER(spell_gesture));
    GtkWidget *spell_scroll = gtk_scrolled_window_new();
    gtk_widget_set_size_request(spell_scroll, -1, 120);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(spell_scroll), spell_view);
    gtk_box_append(GTK_BOX(box), spell_scroll);
    GtkWidget *spell_buttons = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *check_button = gtk_button_new_with_label("Проверить");
    GtkWidget *apply_button = gtk_button_new_with_label("Применить первые варианты");
    gtk_box_append(GTK_BOX(spell_buttons), check_button);
    gtk_box_append(GTK_BOX(spell_buttons), apply_button);
    gtk_box_append(GTK_BOX(box), spell_buttons);
    g_signal_connect(check_button, "clicked", G_CALLBACK(on_check_spelling), state);
    g_signal_connect(apply_button, "clicked", G_CALLBACK(on_apply_spelling), state);
    GtkWidget *results_view = make_text_view(&state->spell_results);
    gtk_text_view_set_editable(GTK_TEXT_VIEW(results_view), FALSE);
    gtk_text_view_set_cursor_visible(GTK_TEXT_VIEW(results_view), FALSE);
    GtkWidget *results_scroll = gtk_scrolled_window_new();
    gtk_widget_set_size_request(results_scroll, -1, 100);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(results_scroll), results_view);
    gtk_box_append(GTK_BOX(box), results_scroll);

    char hotkey_value[128] = {};
    char highlight_color_value[32] = {};
    int hotkey_action_value = 0;
    int highlight_style_value = 0;
    layoutly_get_hotkey(hotkey_value, sizeof(hotkey_value), &hotkey_action_value);
    layoutly_get_spell_highlight(highlight_color_value, sizeof(highlight_color_value),
                                 &highlight_style_value);
    append_heading(GTK_BOX(box), "Горячая клавиша и подсветка");
    const char *hotkeys[] = {
        "Ctrl+Shift+Space", "Ctrl+Alt+Space", "Alt+Shift+Space", NULL
    };
    const char *hotkey_actions[] = {
        "Переключить автоисправление орфографии",
        "Исправить последнее слово",
        NULL
    };
    GtkWidget *hotkey_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    state->hotkey = GTK_DROP_DOWN(gtk_drop_down_new_from_strings(hotkeys));
    state->hotkey_action = GTK_DROP_DOWN(gtk_drop_down_new_from_strings(hotkey_actions));
    guint hotkey_index = 0;
    if (g_strcmp0(hotkey_value, "Ctrl+Alt+Space") == 0)
        hotkey_index = 1;
    else if (g_strcmp0(hotkey_value, "Alt+Shift+Space") == 0)
        hotkey_index = 2;
    gtk_drop_down_set_selected(state->hotkey, hotkey_index);
    gtk_drop_down_set_selected(state->hotkey_action, hotkey_action_value);
    gtk_box_append(GTK_BOX(hotkey_row), GTK_WIDGET(state->hotkey));
    gtk_box_append(GTK_BOX(hotkey_row), GTK_WIDGET(state->hotkey_action));
    gtk_box_append(GTK_BOX(box), hotkey_row);
    g_signal_connect(state->hotkey, "notify::selected",
                     G_CALLBACK(on_hotkey_changed), state);
    g_signal_connect(state->hotkey_action, "notify::selected",
                     G_CALLBACK(on_hotkey_changed), state);

    GtkWidget *highlight_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    state->highlight_color = GTK_ENTRY(gtk_entry_new());
    gtk_editable_set_text(GTK_EDITABLE(state->highlight_color), highlight_color_value);
    const char *highlight_styles[] = {
        "Волнистое подчёркивание", "Сплошное подчёркивание", NULL
    };
    state->highlight_style = GTK_DROP_DOWN(
        gtk_drop_down_new_from_strings(highlight_styles));
    gtk_drop_down_set_selected(state->highlight_style, highlight_style_value);
    gtk_widget_set_hexpand(GTK_WIDGET(state->highlight_color), TRUE);
    gtk_box_append(GTK_BOX(highlight_row), GTK_WIDGET(state->highlight_color));
    gtk_box_append(GTK_BOX(highlight_row), GTK_WIDGET(state->highlight_style));
    gtk_box_append(GTK_BOX(box), highlight_row);
    g_signal_connect(state->highlight_color, "notify::text",
                     G_CALLBACK(on_highlight_changed), state);
    g_signal_connect(state->highlight_style, "notify::selected",
                     G_CALLBACK(on_highlight_changed), state);

    append_heading(GTK_BOX(box), "Дополнительно");
    add_switch_row(GTK_BOX(box), "Отменять исправление: Ctrl+Z", &state->undo,
                   layoutly_is_undo_enabled(), G_CALLBACK(on_undo_changed), state);
    add_switch_row(GTK_BOX(box), "Запускать AutoEdit в панели и выбирать его при входе",
                   &state->autostart,
                   layoutly_is_autostart_enabled(), G_CALLBACK(on_autostart_changed), state);
    add_switch_row(GTK_BOX(box), "Автоисправление орфографии при вводе",
                   &state->spell_autocorrect,
                   layoutly_is_spell_autocorrect_enabled(),
                   G_CALLBACK(on_spell_autocorrect_changed), state);

    state->status = gtk_label_new(
        state->layout_ids->len > 1
            ? "Закройте окно, чтобы оставить AutoEdit в панели. Нажмите иконку левой кнопкой, чтобы открыть настройки. Ctrl+Z требует поддержки surrounding text."
            : "Не удалось найти системные раскладки; проверьте настройки GNOME.");
    gtk_label_set_wrap(GTK_LABEL(state->status), TRUE);
    gtk_widget_set_halign(state->status, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(box), state->status);

    gtk_window_present(GTK_WINDOW(window));
}

int main(int argc, char **argv) {
    GtkApplication *application =
        gtk_application_new("io.github.antona7399.layoutly.gnome",
                            G_APPLICATION_DEFAULT_FLAGS);
    g_signal_connect(application, "activate", G_CALLBACK(activate), NULL);
    const int status = g_application_run(G_APPLICATION(application), argc, argv);
    g_object_unref(application);
    return status;
}
