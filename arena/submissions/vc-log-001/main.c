#define _POSIX_C_SOURCE 200809L
#include <ctype.h>
#include <json-c/json.h>
#include <math.h>
#include <stdio.h>
#include <stdint.h>
#include <sys/types.h>
#include <stdlib.h>
#include <string.h>

#define MAX_LINE_BYTES 65536U
#define MAX_TOTAL_INPUT_BYTES 16777216U
#define MAX_INPUT_LINES 100000U
#define MAX_SAFE_JSON_NUMBER 9007199254740991.0

typedef struct {
    char *event_id;
    char *timestamp;
    size_t line_number;
    char *canonical_json;
    struct json_object *record;
} EventRecord;

static char *ascii_trim_copy(const char *value) {
    const unsigned char *start = (const unsigned char *)value;
    while (*start && isspace(*start)) ++start;
    const unsigned char *end = start + strlen((const char *)start);
    while (end > start && isspace(end[-1])) --end;
    size_t length = (size_t)(end - start);
    char *copy = (char *)malloc(length + 1U);
    if (copy == NULL) return NULL;
    memcpy(copy, start, length);
    copy[length] = '\0';
    return copy;
}

static int is_ascii_string(const char *value) {
    for (const unsigned char *cursor = (const unsigned char *)value; *cursor; ++cursor) {
        if (*cursor >= 0x80U || *cursor < 0x20U || *cursor == 0x7fU) return 0;
    }
    return 1;
}

static int decimal_value(const char *value, size_t start, size_t count) {
    int result = 0;
    for (size_t index = start; index < start + count; ++index) {
        if (value[index] < '0' || value[index] > '9') return -1;
        result = result * 10 + (value[index] - '0');
    }
    return result;
}

static int is_canonical_timestamp(const char *value) {
    if (strlen(value) != 27U
        || value[4] != '-' || value[7] != '-' || value[10] != 'T'
        || value[13] != ':' || value[16] != ':' || value[19] != '.' || value[26] != 'Z') {
        return 0;
    }
    const int year = decimal_value(value, 0, 4);
    const int month = decimal_value(value, 5, 2);
    const int day = decimal_value(value, 8, 2);
    const int hour = decimal_value(value, 11, 2);
    const int minute = decimal_value(value, 14, 2);
    const int second = decimal_value(value, 17, 2);
    for (size_t index = 20; index <= 25; ++index) {
        if (value[index] < '0' || value[index] > '9') return 0;
    }
    if (year < 1 || month < 1 || month > 12 || hour < 0 || hour > 23
        || minute < 0 || minute > 59 || second < 0 || second > 59) {
        return 0;
    }
    const int leap_year = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
    const int month_days[] = {31, leap_year ? 29 : 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    return day >= 1 && day <= month_days[month - 1];
}

static int is_scalar(struct json_object *value) {
    enum json_type type = json_object_get_type(value);
    if (type == json_type_string || type == json_type_boolean || type == json_type_null) return 1;
    if (type == json_type_int) {
        return fabs((double)json_object_get_int64(value)) <= MAX_SAFE_JSON_NUMBER;
    }
    if (type == json_type_double) {
        double number = json_object_get_double(value);
        return isfinite(number) && fabs(number) <= MAX_SAFE_JSON_NUMBER;
    }
    return 0;
}

static int compare_key_strings(const void *left, const void *right) {
    const char *const *a = (const char *const *)left;
    const char *const *b = (const char *const *)right;
    return strcmp(*a, *b);
}

static char *canonical_json_string(struct json_object *object) {
    size_t count = (size_t)json_object_object_length(object);
    size_t index = 0U;
    char **keys = (char **)calloc(count, sizeof(char *));
    struct json_object *sorted = json_object_new_object();
    char *copy = NULL;
    if ((count > 0U && keys == NULL) || sorted == NULL) {
        free(keys);
        if (sorted != NULL) json_object_put(sorted);
        return NULL;
    }
    json_object_object_foreach(object, key, value) {
        (void)value;
        keys[index++] = (char *)key;
    }
    qsort(keys, count, sizeof(char *), compare_key_strings);
    for (index = 0; index < count; ++index) {
        struct json_object *value = NULL;
        if (!json_object_object_get_ex(object, keys[index], &value) ||
            json_object_object_add(sorted, keys[index], json_object_get(value)) != 0) {
            json_object_put(sorted);
            free(keys);
            return NULL;
        }
    }
    {
        const char *serialized = json_object_to_json_string_ext(
            sorted, JSON_C_TO_STRING_PLAIN | JSON_C_TO_STRING_NOSLASHESCAPE
        );
        if (serialized != NULL) {
            size_t length = strlen(serialized);
            copy = (char *)malloc(length + 1U);
            if (copy != NULL) memcpy(copy, serialized, length + 1U);
        }
    }
    json_object_put(sorted);
    free(keys);
    return copy;
}

static void append_malformed(struct json_object *malformed, size_t line_number, const char *error) {
    struct json_object *row = json_object_new_object();
    if (row == NULL) exit(2);
    json_object_object_add(row, "line", json_object_new_uint64((uint64_t)line_number));
    json_object_object_add(row, "error", json_object_new_string(error));
    json_object_array_add(malformed, row);
}

static void free_record(EventRecord *record) {
    free(record->event_id);
    free(record->timestamp);
    free(record->canonical_json);
    if (record->record != NULL) json_object_put(record->record);
    record->event_id = NULL;
    record->timestamp = NULL;
    record->record = NULL;
}

static int normalize_line(const char *line, size_t line_number, EventRecord *output, const char **error) {
    const size_t line_length = strlen(line);
    if (line_length > MAX_LINE_BYTES) {
        *error = "line_exceeds_size_limit";
        return 0;
    }

    struct json_tokener *tokener = json_tokener_new();
    if (tokener == NULL) exit(2);
    struct json_object *parsed = json_tokener_parse_ex(tokener, line, (int)line_length);
    const enum json_tokener_error parse_error = json_tokener_get_error(tokener);
    size_t consumed = json_tokener_get_parse_end(tokener);
    if (parse_error != json_tokener_success) {
        json_tokener_free(tokener);
        if (parsed != NULL) json_object_put(parsed);
        *error = "invalid_json";
        return 0;
    }
    while (consumed < line_length && isspace((unsigned char)line[consumed])) ++consumed;
    json_tokener_free(tokener);
    if (consumed != line_length) {
        if (parsed != NULL) json_object_put(parsed);
        *error = "invalid_json";
        return 0;
    }
    if (json_object_get_type(parsed) != json_type_object) {
        if (parsed != NULL) json_object_put(parsed);
        *error = "record_must_be_object";
        return 0;
    }

    struct json_object *normalized = json_object_new_object();
    if (normalized == NULL) exit(2);
    json_object_object_foreach(parsed, key, value) {
        char *normalized_key = ascii_trim_copy(key);
        if (normalized_key == NULL) exit(2);
        if (normalized_key[0] == '\0') {
            free(normalized_key);
            continue;
        }
        if (!is_scalar(value)) {
            free(normalized_key);
            json_object_put(normalized);
            json_object_put(parsed);
            *error = "optional_fields_must_be_scalar";
            return 0;
        }
        json_object_object_add(normalized, normalized_key, json_object_get(value));
        free(normalized_key);
    }
    json_object_put(parsed);

    struct json_object *id_value = NULL;
    struct json_object *timestamp_value = NULL;
    struct json_object *type_value = NULL;
    if (!json_object_object_get_ex(normalized, "event_id", &id_value)
        || !json_object_object_get_ex(normalized, "timestamp", &timestamp_value)
        || !json_object_object_get_ex(normalized, "event_type", &type_value)
        || json_object_get_type(id_value) != json_type_string
        || json_object_get_type(timestamp_value) != json_type_string
        || json_object_get_type(type_value) != json_type_string) {
        json_object_put(normalized);
        *error = "required_fields_must_be_nonempty_ascii_strings";
        return 0;
    }

    const char *raw_id = json_object_get_string(id_value);
    const char *raw_timestamp = json_object_get_string(timestamp_value);
    const char *raw_type = json_object_get_string(type_value);
    if (strlen(raw_id) != (size_t)json_object_get_string_len(id_value)
        || strlen(raw_timestamp) != (size_t)json_object_get_string_len(timestamp_value)
        || strlen(raw_type) != (size_t)json_object_get_string_len(type_value)) {
        json_object_put(normalized);
        *error = "required_fields_must_be_nonempty_ascii_strings";
        return 0;
    }
    char *event_id = ascii_trim_copy(raw_id);
    char *timestamp = ascii_trim_copy(raw_timestamp);
    char *event_type = ascii_trim_copy(raw_type);
    if (event_id == NULL || timestamp == NULL || event_type == NULL) exit(2);
    if (event_id[0] == '\0' || timestamp[0] == '\0' || event_type[0] == '\0'
        || !is_ascii_string(event_id) || !is_ascii_string(timestamp) || !is_ascii_string(event_type)) {
        free(event_id); free(timestamp); free(event_type);
        json_object_put(normalized);
        *error = "required_fields_must_be_nonempty_ascii_strings";
        return 0;
    }
    if (!is_canonical_timestamp(timestamp)) {
        free(event_id); free(timestamp); free(event_type);
        json_object_put(normalized);
        *error = "timestamp_must_be_canonical_utc_microseconds";
        return 0;
    }
    for (char *cursor = event_type; *cursor; ++cursor) {
        *cursor = (char)tolower((unsigned char)*cursor);
    }
    json_object_object_add(normalized, "event_id", json_object_new_string(event_id));
    json_object_object_add(normalized, "timestamp", json_object_new_string(timestamp));
    json_object_object_add(normalized, "event_type", json_object_new_string(event_type));

    output->canonical_json = canonical_json_string(normalized);
    if (output->canonical_json == NULL) {
        free(event_id);
        free(timestamp);
        free(event_type);
        json_object_put(normalized);
        *error = "canonical_serialization_failed";
        return 0;
    }
    output->event_id = event_id;
    output->timestamp = timestamp;
    output->line_number = line_number;
    output->record = normalized;
    free(event_type);
    return 1;
}

static int compare_by_id_latest_first(const void *left, const void *right) {
    const EventRecord *a = (const EventRecord *)left;
    const EventRecord *b = (const EventRecord *)right;
    int id_order = strcmp(a->event_id, b->event_id);
    if (id_order != 0) return id_order;
    int timestamp_order = strcmp(b->timestamp, a->timestamp);
    if (timestamp_order != 0) return timestamp_order;
    int canonical_order = strcmp(b->canonical_json, a->canonical_json);
    if (canonical_order != 0) return canonical_order;
    if (a->line_number < b->line_number) return -1;
    if (a->line_number > b->line_number) return 1;
    return 0;
}

static int compare_by_timestamp(const void *left, const void *right) {
    const EventRecord *a = (const EventRecord *)left;
    const EventRecord *b = (const EventRecord *)right;
    int timestamp_order = strcmp(a->timestamp, b->timestamp);
    return timestamp_order != 0 ? timestamp_order : strcmp(a->event_id, b->event_id);
}

static int consume_line(char *line, size_t length, int too_long, size_t line_number,
                        EventRecord **records, size_t *valid_count, size_t *capacity,
                        struct json_object *malformed) {
    if (too_long) return -1;
    if (length > 0 && line[length - 1] == '\r') --length;
    line[length] = '\0';
    EventRecord record = {0};
    const char *error = NULL;
    if (!normalize_line(line, line_number, &record, &error)) {
        append_malformed(malformed, line_number, error);
        return 0;
    }
    if (*valid_count == *capacity) {
        if (*capacity >= MAX_INPUT_LINES) { free_record(&record); return -1; }
        size_t next_capacity = *capacity * 2U;
        if (next_capacity > MAX_INPUT_LINES) next_capacity = MAX_INPUT_LINES;
        EventRecord *grown = (EventRecord *)realloc(*records, next_capacity * sizeof(EventRecord));
        if (grown == NULL) { free_record(&record); return -1; }
        *records = grown;
        *capacity = next_capacity;
    }
    (*records)[(*valid_count)++] = record;
    return 0;
}

int main(void) {
    size_t line_number = 0;
    size_t valid_count = 0;
    size_t capacity = 1024;
    size_t total_bytes = 0;
    size_t line_length = 0;
    int too_long = 0;
    int pending = 0;
    char line[MAX_LINE_BYTES + 1U];
    EventRecord *records = (EventRecord *)calloc(capacity, sizeof(EventRecord));
    struct json_object *malformed = json_object_new_array();
    if (records == NULL || malformed == NULL) return 2;

    int character;
    while ((character = fgetc(stdin)) != EOF) {
        if (total_bytes >= MAX_TOTAL_INPUT_BYTES) return 2;
        ++total_bytes;
        if (character == '\n') {
            ++line_number;
            if (line_number > MAX_INPUT_LINES || consume_line(line, line_length, too_long, line_number,
                    &records, &valid_count, &capacity, malformed) != 0) return 2;
            line_length = 0;
            too_long = 0;
            pending = 0;
            continue;
        }
        pending = 1;
        if (!too_long) {
            if (line_length >= MAX_LINE_BYTES) {
                too_long = 1;
            } else {
                line[line_length++] = (char)character;
            }
        }
    }
    if (ferror(stdin)) return 2;
    if (pending) {
        ++line_number;
        if (line_number > MAX_INPUT_LINES || consume_line(line, line_length, too_long, line_number,
                &records, &valid_count, &capacity, malformed) != 0) return 2;
    }

    qsort(records, valid_count, sizeof(EventRecord), compare_by_id_latest_first);
    size_t unique_count = 0;
    for (size_t index = 0; index < valid_count; ++index) {
        if (unique_count == 0 || strcmp(records[index].event_id, records[unique_count - 1].event_id) != 0) {
            if (unique_count != index) {
                records[unique_count] = records[index];
                records[index] = (EventRecord){0};
            }
            ++unique_count;
        } else {
            free_record(&records[index]);
        }
    }
    qsort(records, unique_count, sizeof(EventRecord), compare_by_timestamp);

    struct json_object *result = json_object_new_object();
    struct json_object *record_array = json_object_new_array();
    if (result == NULL || record_array == NULL) return 2;
    for (size_t index = 0; index < unique_count; ++index) {
        json_object_array_add(record_array, records[index].record);
        records[index].record = NULL;
    }
    json_object_object_add(result, "records", record_array);
    json_object_object_add(result, "malformed", malformed);
    json_object_object_add(result, "duplicate_ids_resolved",
                           json_object_new_uint64((uint64_t)(valid_count - unique_count)));
    puts(json_object_to_json_string_ext(result, JSON_C_TO_STRING_PLAIN));

    for (size_t index = 0; index < unique_count; ++index) free_record(&records[index]);
    free(records);
    json_object_put(result);
    return 0;
}
