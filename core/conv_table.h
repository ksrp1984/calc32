#pragma once

typedef struct {
    unsigned int unit;
    const char *formula_from;
    const char *formula_to;
} conv_t;

typedef struct {
    const unsigned int   category;
    const conv_t *items;
} conv_category_t;

#ifdef __cplusplus
extern "C" {
#endif
extern const conv_category_t conv_table[];
extern const unsigned int conv_table_len;
#ifdef __cplusplus
}
#endif
