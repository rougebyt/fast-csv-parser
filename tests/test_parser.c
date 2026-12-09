#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include "../include/csv_parser.h"

char* create_temp_csv(const char *data, char *template) {
    strcpy(template, "/tmp/csv.XXXXXX");
    int fd = mkstemp(template);
    if (fd == -1) return NULL;

    FILE *f = fdopen(fd, "w");
    if (!f) { close(fd); unlink(template); return NULL; }

    if (fprintf(f, "%s", data) < 0) {
        fclose(f); unlink(template); return NULL;
    }

    fclose(f);
    return template;
}

static void check_csv_case(const char *name, const char *csv_data,
                           const char *expected[][4], const int *field_counts,
                           int expected_rows) {
    char filename[] = "/tmp/csv.XXXXXX";
    char *path = create_temp_csv(csv_data, filename);
    if (!path) {
        fprintf(stderr, "FAIL: %s: could not create input\n", name);
        exit(1);
    }

    CSVParser *parser = csv_parser_new(path, ',', '"');
    if (!parser) {
        fprintf(stderr, "FAIL: %s: csv_parser_new failed\n", name);
        unlink(path);
        exit(1);
    }

    for (int row_index = 0; row_index < expected_rows; row_index++) {
        CSVRow *row = csv_parser_next(parser);
        if (!row || row->field_count != field_counts[row_index]) {
            fprintf(stderr, "FAIL: %s: incorrect row %d field count\n", name, row_index);
            csv_parser_free(parser);
            unlink(path);
            exit(1);
        }
        for (int field_index = 0; field_index < row->field_count; field_index++) {
            if (strcmp(row->fields[field_index], expected[row_index][field_index]) != 0) {
                fprintf(stderr, "FAIL: %s: incorrect value at row %d field %d\n",
                        name, row_index, field_index);
                csv_parser_free(parser);
                unlink(path);
                exit(1);
            }
        }
    }

    if (csv_parser_next(parser) != NULL) {
        fprintf(stderr, "FAIL: %s: unexpected extra row\n", name);
        csv_parser_free(parser);
        unlink(path);
        exit(1);
    }

    csv_parser_free(parser);
    unlink(path);
    printf("PASS: %s\n", name);
}

static void check_malformed_csv(const char *name, const char *csv_data) {
    char filename[] = "/tmp/csv.XXXXXX";
    char *path = create_temp_csv(csv_data, filename);
    if (!path) {
        fprintf(stderr, "FAIL: %s: could not create input\n", name);
        exit(1);
    }

    CSVParser *parser = csv_parser_new(path, ',', '"');
    if (!parser || csv_parser_next(parser) != NULL) {
        fprintf(stderr, "FAIL: %s: malformed quotes were accepted\n", name);
        csv_parser_free(parser);
        unlink(path);
        exit(1);
    }

    csv_parser_free(parser);
    unlink(path);
    printf("PASS: %s\n", name);
}

int main(void) {
    const char *basic[][4] = {
        {"name", "age", "city"},
        {"Moibon", "25", "Addis"},
        {"Alice", "30", "NY"}
    };
    const int basic_counts[] = {3, 3, 3};
    check_csv_case("ordinary LF records", "name,age,city\nMoibon,25,Addis\nAlice,30,NY\n",
                   basic, basic_counts, 3);

    const char *crlf[][4] = {{"name", "age"}, {"Ada", "37"}};
    const int crlf_counts[] = {2, 2};
    check_csv_case("CRLF records", "name,age\r\nAda,37\r\n", crlf, crlf_counts, 2);

    check_csv_case("empty file", "", NULL, NULL, 0);

    const char *empty_fields[][4] = {
        {"", "middle", ""},
        {"1", "", "3"},
        {"last", "", ""}
    };
    const int empty_field_counts[] = {3, 3, 2};
    check_csv_case("empty fields", ",middle,\n1,,3\nlast,\n",
                   empty_fields, empty_field_counts, 3);

    const char *quoted_comma[][4] = {{"1", "hello, world"}};
    const int quoted_comma_counts[] = {2};
    check_csv_case("quoted comma", "1,\"hello, world\"\n",
                   quoted_comma, quoted_comma_counts, 1);

    const char *escaped_quotes[][4] = {{"\"quoted\""}};
    const int escaped_quote_counts[] = {1};
    check_csv_case("escaped double quotes", "\"\"\"quoted\"\"\"\n",
                   escaped_quotes, escaped_quote_counts, 1);

    const char *quoted_newline[][4] = {{"first\nsecond", "value"}, {"next", "row"}};
    const int quoted_newline_counts[] = {2, 2};
    check_csv_case("quoted field newline", "\"first\nsecond\",value\nnext,row\n",
                   quoted_newline, quoted_newline_counts, 2);

    check_malformed_csv("unterminated quoted field", "a,\"unterminated\n");
    check_malformed_csv("characters after closing quote", "\"closed\"x,value\n");
    printf("All tests passed!\n");
    return 0;
}