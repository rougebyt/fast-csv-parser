#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include "../include/csv_parser.h"

static int ensure_capacity(CSVRow *row, int needed) {
    if (row->capacity < needed) {
        int new_cap = needed < 16 ? 16 : needed * 2;
        char **new_fields = realloc(row->fields, new_cap * sizeof(char*));
        if (!new_fields) return 0;
        row->fields = new_fields;
        row->capacity = new_cap;
    }
    return 1;
}

static int append_char(char **field, size_t *length, size_t *capacity, char value) {
    if (*length > SIZE_MAX - 2) return 0;
    size_t needed = *length + 2;
    if (*capacity < needed) {
        size_t new_capacity = *capacity ? *capacity : 16;
        while (new_capacity < needed) {
            if (new_capacity > SIZE_MAX / 2) return 0;
            new_capacity *= 2;
        }
        char *new_field = realloc(*field, new_capacity);
        if (!new_field) return 0;
        *field = new_field;
        *capacity = new_capacity;
    }
    (*field)[(*length)++] = value;
    return 1;
}

static void row_reset(CSVRow *row) {
    for (int i = 0; i < row->field_count; i++) {
        free(row->fields[i]);
    }
    row->field_count = 0;
}

CSVParser* csv_parser_new(const char *filename, char delimiter, char quote) {
    int fd = open(filename, O_RDONLY);
    if (fd < 0) return NULL;

    struct stat st;
    if (fstat(fd, &st) < 0) { close(fd); return NULL; }

    if (st.st_size < 0 || (uintmax_t)st.st_size >= SIZE_MAX) {
        close(fd);
        return NULL;
    }

    size_t size = (size_t)st.st_size;
    char *data = NULL;
    if (size > 0) {
        char *mapped = mmap(NULL, size, PROT_READ, MAP_PRIVATE, fd, 0);
        if (mapped == MAP_FAILED) { close(fd); return NULL; }

        data = malloc(size + 1);
        if (!data) {
            munmap(mapped, size);
            close(fd);
            return NULL;
        }
        memcpy(data, mapped, size);
        data[size] = '\0';
        munmap(mapped, size);
    }
    close(fd);

    CSVParser *p = calloc(1, sizeof(CSVParser));
    if (!p) { free(data); return NULL; }

    p->data = data;
    p->size = size;
    p->pos = 0;
    p->delimiter = delimiter;
    p->quote = quote;

    return p;
}

void csv_parser_free(CSVParser *parser) {
    if (!parser) return;
    row_reset(&parser->current_row);
    free(parser->current_row.fields);
    free(parser->data);
    free(parser);
}

CSVRow* csv_parser_next(CSVParser *parser) {
    if (parser->pos >= parser->size) return NULL;

    row_reset(&parser->current_row);

    size_t pos = parser->pos;

    for (;;) {
        if (!ensure_capacity(&parser->current_row, parser->current_row.field_count + 1)) return NULL;

        int is_quoted = 0;
        if (pos < parser->size && parser->data[pos] == parser->quote) {
            is_quoted = 1;
            pos++;
        }

        char *field = NULL;
        size_t field_length = 0;
        size_t field_capacity = 0;
        int closed_quote = !is_quoted;

        while (pos < parser->size) {
            char c = parser->data[pos];

            if (is_quoted) {
                if (c == parser->quote) {
                    if (pos + 1 < parser->size && parser->data[pos + 1] == parser->quote) {
                        if (!append_char(&field, &field_length, &field_capacity, parser->quote)) {
                            free(field);
                            row_reset(&parser->current_row);
                            return NULL;
                        }
                        pos += 2;
                    } else {
                        pos++;
                        closed_quote = 1;
                        break;
                    }
                } else {
                    if (!append_char(&field, &field_length, &field_capacity, c)) {
                        free(field);
                        row_reset(&parser->current_row);
                        return NULL;
                    }
                    pos++;
                }
            } else {
                if (c == parser->delimiter || c == '\n' || c == '\r') {
                    break;
                }
                if (c == parser->quote || !append_char(&field, &field_length, &field_capacity, c)) {
                    free(field);
                    row_reset(&parser->current_row);
                    parser->pos = parser->size;
                    return NULL;
                }
                pos++;
            }
        }

        if (is_quoted && !closed_quote) {
            free(field);
            row_reset(&parser->current_row);
            parser->pos = parser->size;
            return NULL;
        }

        if (is_quoted && pos < parser->size && parser->data[pos] != parser->delimiter &&
            parser->data[pos] != '\n' && parser->data[pos] != '\r') {
            free(field);
            row_reset(&parser->current_row);
            parser->pos = parser->size;
            return NULL;
        }

        if (!append_char(&field, &field_length, &field_capacity, '\0')) {
            free(field);
            row_reset(&parser->current_row);
            return NULL;
        }

        parser->current_row.fields[parser->current_row.field_count++] = field;

        if (pos < parser->size && parser->data[pos] == parser->delimiter) {
            pos++;
            continue;
        }
        break;
    }

    if (pos < parser->size && (parser->data[pos] == '\n' || parser->data[pos] == '\r')) {
        if (parser->data[pos] == '\r' && pos + 1 < parser->size && parser->data[pos + 1] == '\n') {
            pos += 2;
        } else {
            pos++;
        }
    }

    parser->pos = pos;

    return parser->current_row.field_count > 0 ? &parser->current_row : NULL;
}