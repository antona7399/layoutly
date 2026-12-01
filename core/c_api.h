#pragma once

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

int layoutly_correct_word(const char *input, char *output, size_t output_size);
int layoutly_is_enabled(void);
int layoutly_set_enabled(int enabled);
int layoutly_get_layouts(char *output, size_t output_size);
int layoutly_get_layout_pair(char *first, size_t first_size,
                             char *second, size_t second_size);
int layoutly_set_layout_pair(const char *first, const char *second);
int layoutly_get_direction(void);
int layoutly_set_direction(int direction);
int layoutly_is_undo_enabled(void);
int layoutly_set_undo_enabled(int enabled);
int layoutly_is_autostart_enabled(void);
int layoutly_set_autostart(int enabled);
int layoutly_get_word_lists(char *words, size_t words_size,
                            char *exceptions, size_t exceptions_size);
int layoutly_set_word_lists(const char *words, const char *exceptions);
int layoutly_get_supported_dictionaries(char *output, size_t output_size);
int layoutly_get_dictionary_pair(char *first, size_t first_size,
                                 char *second, size_t second_size);
int layoutly_set_dictionary_pair(const char *first, const char *second);
int layoutly_get_dictionary_packages(const char *first, const char *second,
                                     char *output, size_t output_size);
int layoutly_is_dictionary_installed(const char *locale);
int layoutly_import_dictionary(const char *locale, const char *dic_path);
int layoutly_spellcheck_text(const char *text, const char *first_locale,
                             const char *second_locale, int apply,
                             char *output, size_t output_size);
int layoutly_is_spell_autocorrect_enabled(void);
int layoutly_set_spell_autocorrect(int enabled);
int layoutly_get_hotkey(char *output, size_t output_size, int *action);
int layoutly_set_hotkey(const char *shortcut, int action);
int layoutly_get_spell_highlight(char *color, size_t color_size, int *style);
int layoutly_set_spell_highlight(const char *color, int style);

#ifdef __cplusplus
}
#endif
