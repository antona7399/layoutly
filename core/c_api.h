#pragma once

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

int layoutly_correct_word(const char *input, char *output, size_t output_size);
int layoutly_is_enabled(void);
int layoutly_set_enabled(int enabled);

#ifdef __cplusplus
}
#endif
