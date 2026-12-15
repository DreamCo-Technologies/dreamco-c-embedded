#define _POSIX_C_SOURCE 200809L
#include "dreamco/training_strategy.h"

#include <ctype.h>
#include <fcntl.h>
#include <math.h>
#include <openssl/sha.h>
#include <json-c/json.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

typedef struct {
    char *context;
    char *token;
    size_t count;
} dc_ngram_entry;

typedef struct {
    char **tokens;
    size_t count;
} dc_sequence;

struct dreamco_training_batch {
    dc_sequence *sequences;
    size_t count;
    size_t tokens_processed;
};

struct dreamco_ngram_model {
    size_t order;
    double alpha;
    char **vocabulary;
    size_t vocabulary_count;
    dc_ngram_entry *entries;
    size_t entry_count;
    int trained;
};

static char *copy_string(const char *value) {
    size_t length;
    char *copy;
    if (value == NULL) return NULL;
    length = strlen(value);
    copy = (char *)malloc(length + 1U);
    if (copy == NULL) return NULL;
    memcpy(copy, value, length + 1U);
    return copy;
}

static int hash_is_valid(const char *value) {
    size_t index;
    if (value == NULL || strlen(value) != 64U) return 0;
    for (index = 0; index < 64U; ++index) {
        unsigned char byte = (unsigned char)value[index];
        if (!((byte >= '0' && byte <= '9') || (byte >= 'a' && byte <= 'f'))) return 0;
    }
    return 1;
}

static int license_is_allowed(const char *license) {
    static const char *const allowed[] = {
        "MIT", "Apache-2.0", "BSD-2-Clause", "BSD-3-Clause",
        "CC-BY-4.0", "PUBLIC-DOMAIN", "PROPRIETARY"
    };
    size_t index;
    if (license == NULL) return 0;
    for (index = 0; index < sizeof(allowed) / sizeof(allowed[0]); ++index) {
        if (strcmp(license, allowed[index]) == 0) return 1;
    }
    return 0;
}

static int validate_split(const dreamco_verified_dataset_split *split, int holdout) {
    if (split == NULL || split->dataset_id == NULL || split->split_id == NULL ||
        split->loader_split_id == NULL || split->data_plane == NULL ||
        strcmp(split->dataset_id, "") == 0 || strcmp(split->split_id, "") == 0 ||
        strcmp(split->split_id, split->loader_split_id) != 0 ||
        !hash_is_valid(split->manifest_sha256) ||
        !hash_is_valid(split->rights_receipt_sha256) ||
        !hash_is_valid(split->provenance_receipt_sha256) ||
        !hash_is_valid(split->split_receipt_sha256) ||
        !license_is_allowed(split->license_id) ||
        !split->rights_verified || !split->provenance_verified || !split->split_hash_verified) {
        return 0;
    }
    if (holdout) {
        return strcmp(split->data_plane, "evaluation_only_holdout") == 0 &&
               split->is_holdout && !split->training_approved;
    }
    return (strcmp(split->data_plane, "dreamco_owned_training") == 0 ||
            strcmp(split->data_plane, "licensed_training") == 0 ||
            strcmp(split->data_plane, "user_contributed_opt_in_training") == 0 ||
            strcmp(split->data_plane, "public_domain_training") == 0 ||
            strcmp(split->data_plane, "permissive_commercial_training") == 0 ||
            strcmp(split->data_plane, "proprietary_training") == 0) &&
           !split->is_holdout && split->training_approved;
}

static int validate_record_set(const dreamco_training_record *records, size_t count,
                               const dreamco_verified_dataset_split *split) {
    size_t left, right;
    if (records == NULL || count == 0U) return 0;
    for (left = 0; left < count; ++left) {
        if (records[left].record_id == NULL || records[left].dataset_id == NULL ||
            records[left].split_id == NULL || records[left].text == NULL ||
            records[left].record_id[0] == '\0' ||
            strcmp(records[left].dataset_id, split->dataset_id) != 0 ||
            strcmp(records[left].split_id, split->split_id) != 0) return 0;
        for (right = 0; right < left; ++right) {
            if (strcmp(records[left].record_id, records[right].record_id) == 0) return 0;
        }
    }
    return 1;
}

int dreamco_training_validate_split_binding(
    const dreamco_verified_data_binding *binding,
    const dreamco_training_record *training_records, size_t training_count,
    const dreamco_training_record *holdout_records, size_t holdout_count,
    const char *expected_holdout_split_id) {
    size_t left, right;
    if (binding == NULL || expected_holdout_split_id == NULL ||
        !validate_split(&binding->training, 0) ||
        !validate_split(&binding->private_holdout, 1) ||
        strcmp(binding->training.dataset_id, binding->private_holdout.dataset_id) == 0 ||
        strcmp(binding->training.split_id, binding->private_holdout.split_id) == 0 ||
        strcmp(binding->private_holdout.split_id, expected_holdout_split_id) != 0 ||
        !validate_record_set(training_records, training_count, &binding->training) ||
        !validate_record_set(holdout_records, holdout_count, &binding->private_holdout)) return 0;
    for (left = 0; left < training_count; ++left) {
        for (right = 0; right < holdout_count; ++right) {
            if (strcmp(training_records[left].record_id, holdout_records[right].record_id) == 0) return 0;
        }
    }
    return 1;
}

void dreamco_training_batch_destroy(dreamco_training_batch *batch) {
    size_t sequence_index, token_index;
    if (batch == NULL) return;
    for (sequence_index = 0; sequence_index < batch->count; ++sequence_index) {
        for (token_index = 0; token_index < batch->sequences[sequence_index].count; ++token_index) {
            free(batch->sequences[sequence_index].tokens[token_index]);
        }
        free(batch->sequences[sequence_index].tokens);
    }
    free(batch->sequences);
    free(batch);
}

static int tokenize_text(const char *text, dc_sequence *sequence) {
    const char *cursor;
    size_t capacity = 0U;
    sequence->tokens = NULL;
    sequence->count = 0U;
    if (text == NULL) return 0;
    cursor = text;
    while (*cursor != '\0') {
        const char *start;
        size_t length;
        char *token;
        while (*cursor != '\0' && isspace((unsigned char)*cursor)) ++cursor;
        if (*cursor == '\0') break;
        start = cursor;
        while (*cursor != '\0' && !isspace((unsigned char)*cursor)) ++cursor;
        length = (size_t)(cursor - start);
        token = (char *)malloc(length + 1U);
        if (token == NULL) return 0;
        memcpy(token, start, length);
        token[length] = '\0';
        if (sequence->count == capacity) {
            size_t next_capacity = capacity == 0U ? 8U : capacity * 2U;
            char **next = (char **)realloc(sequence->tokens, next_capacity * sizeof(char *));
            if (next == NULL) {
                free(token);
                return 0;
            }
            sequence->tokens = next;
            capacity = next_capacity;
        }
        sequence->tokens[sequence->count++] = token;
    }
    return 1;
}

static int prepare_data(void *context, const dreamco_training_record *records,
                        size_t record_count, dreamco_training_batch **out_batch) {
    dreamco_training_batch *batch;
    size_t index;
    (void)context;
    if (records == NULL || record_count == 0U || out_batch == NULL) return 0;
    batch = (dreamco_training_batch *)calloc(1U, sizeof(*batch));
    if (batch == NULL) return 0;
    batch->sequences = (dc_sequence *)calloc(record_count, sizeof(dc_sequence));
    if (batch->sequences == NULL) {
        free(batch);
        return 0;
    }
    batch->count = record_count;
    for (index = 0; index < record_count; ++index) {
        if (!tokenize_text(records[index].text, &batch->sequences[index])) {
            dreamco_training_batch_destroy(batch);
            return 0;
        }
        batch->tokens_processed += batch->sequences[index].count;
    }
    *out_batch = batch;
    return 1;
}

static int add_vocabulary(dreamco_ngram_model *model, const char *token) {
    size_t index;
    char **next;
    for (index = 0; index < model->vocabulary_count; ++index) {
        if (strcmp(model->vocabulary[index], token) == 0) return 1;
    }
    next = (char **)realloc(model->vocabulary, (model->vocabulary_count + 1U) * sizeof(char *));
    if (next == NULL) return 0;
    model->vocabulary = next;
    model->vocabulary[model->vocabulary_count] = copy_string(token);
    if (model->vocabulary[model->vocabulary_count] == NULL) return 0;
    model->vocabulary_count++;
    return 1;
}

static char *make_context_key(char *const *tokens, size_t start, size_t end) {
    size_t index, total = 1U, offset = 0U;
    char *context;
    for (index = start; index < end; ++index) {
        total += (size_t)snprintf(NULL, 0, "%zu:", strlen(tokens[index])) + strlen(tokens[index]) + 1U;
    }
    context = (char *)malloc(total);
    if (context == NULL) return NULL;
    context[0] = '\0';
    for (index = start; index < end; ++index) {
        int written = snprintf(context + offset, total - offset, "%zu:%s|", strlen(tokens[index]), tokens[index]);
        if (written < 0 || (size_t)written >= total - offset) {
            free(context);
            return NULL;
        }
        offset += (size_t)written;
    }
    return context;
}

static int add_count(dreamco_ngram_model *model, const char *context, const char *token) {
    size_t index;
    dc_ngram_entry *next;
    for (index = 0; index < model->entry_count; ++index) {
        if (strcmp(model->entries[index].context, context) == 0 &&
            strcmp(model->entries[index].token, token) == 0) {
            model->entries[index].count++;
            return 1;
        }
    }
    next = (dc_ngram_entry *)realloc(model->entries, (model->entry_count + 1U) * sizeof(dc_ngram_entry));
    if (next == NULL) return 0;
    model->entries = next;
    model->entries[model->entry_count].context = copy_string(context);
    model->entries[model->entry_count].token = copy_string(token);
    if (model->entries[model->entry_count].context == NULL ||
        model->entries[model->entry_count].token == NULL) {
        free(model->entries[model->entry_count].context);
        free(model->entries[model->entry_count].token);
        return 0;
    }
    model->entries[model->entry_count].count = 1U;
    model->entry_count++;
    return 1;
}

static int train_step(void *context, const dreamco_training_batch *batch,
                      dreamco_training_step_metrics *metrics) {
    dreamco_ngram_model *model = (dreamco_ngram_model *)context;
    size_t sequence_index, index;
    static char start_token[] = "<s>";
    static char end_token[] = "</s>";
    if (model == NULL || batch == NULL || batch->count == 0U || metrics == NULL) return 0;
    for (index = 0; index < model->vocabulary_count; ++index) free(model->vocabulary[index]);
    free(model->vocabulary);
    model->vocabulary = NULL;
    model->vocabulary_count = 0U;
    for (index = 0; index < model->entry_count; ++index) {
        free(model->entries[index].context);
        free(model->entries[index].token);
    }
    free(model->entries);
    model->entries = NULL;
    model->entry_count = 0U;
    model->trained = 0;
    if (!add_vocabulary(model, "<unk>") || !add_vocabulary(model, "</s>")) return 0;

    for (sequence_index = 0; sequence_index < batch->count; ++sequence_index) {
        const dc_sequence *sequence = &batch->sequences[sequence_index];
        size_t padded_count = model->order - 1U + sequence->count + 1U;
        char **padded = (char **)calloc(padded_count, sizeof(char *));
        if (padded == NULL) return 0;
        for (index = 0; index < model->order - 1U; ++index) padded[index] = start_token;
        for (index = 0; index < sequence->count; ++index) {
            padded[model->order - 1U + index] = sequence->tokens[index];
            if (!add_vocabulary(model, sequence->tokens[index])) {
                free(padded);
                return 0;
            }
        }
        padded[padded_count - 1U] = end_token;
        for (index = model->order - 1U; index < padded_count; ++index) {
            size_t start = index >= model->order - 1U ? index - (model->order - 1U) : 0U;
            char *key = make_context_key(padded, start, index);
            int ok;
            if (key == NULL) {
                free(padded);
                return 0;
            }
            ok = add_count(model, key, padded[index]);
            free(key);
            if (!ok) {
                free(padded);
                return 0;
            }
        }
        free(padded);
    }
    model->trained = 1;
    metrics->tokens_processed = batch->tokens_processed;
    metrics->training_sequences = (double)batch->count;
    return 1;
}

static int vocabulary_contains(const dreamco_ngram_model *model, const char *token) {
    size_t index;
    for (index = 0; index < model->vocabulary_count; ++index) {
        if (strcmp(model->vocabulary[index], token) == 0) return 1;
    }
    return 0;
}

static double token_probability(const dreamco_ngram_model *model, const char *token,
                                char *const *context_tokens, size_t context_count) {
    size_t index, total = 0U, count = 0U;
    size_t start = context_count > model->order - 1U ? context_count - (model->order - 1U) : 0U;
    char *context = make_context_key(context_tokens, start, context_count);
    const char *normalized = vocabulary_contains(model, token) ? token : "<unk>";
    double denominator;
    if (context == NULL) return NAN;
    for (index = 0; index < model->entry_count; ++index) {
        if (strcmp(model->entries[index].context, context) == 0) {
            total += model->entries[index].count;
            if (strcmp(model->entries[index].token, normalized) == 0) count = model->entries[index].count;
        }
    }
    free(context);
    denominator = (double)total + model->alpha * (double)model->vocabulary_count;
    return ((double)count + model->alpha) / denominator;
}

static int evaluate(void *context, const dreamco_training_record *records,
                    size_t record_count, const char *suite_id, const char *split_id,
                    dreamco_training_metric *metric) {
    dreamco_ngram_model *model = (dreamco_ngram_model *)context;
    dreamco_training_batch *batch = NULL;
    size_t sequence_index, index, sample_count = 0U;
    double negative_log_likelihood = 0.0;
    static char start_token[] = "<s>";
    static char end_token[] = "</s>";
    if (model == NULL || !model->trained || suite_id == NULL || split_id == NULL ||
        suite_id[0] == '\0' || split_id[0] == '\0' || metric == NULL ||
        !prepare_data(context, records, record_count, &batch)) return 0;
    for (sequence_index = 0; sequence_index < batch->count; ++sequence_index) {
        const dc_sequence *sequence = &batch->sequences[sequence_index];
        size_t padded_count = model->order - 1U + sequence->count + 1U;
        char **padded = (char **)calloc(padded_count, sizeof(char *));
        if (padded == NULL) {
            dreamco_training_batch_destroy(batch);
            return 0;
        }
        for (index = 0; index < model->order - 1U; ++index) padded[index] = start_token;
        for (index = 0; index < sequence->count; ++index) padded[model->order - 1U + index] = sequence->tokens[index];
        padded[padded_count - 1U] = end_token;
        for (index = model->order - 1U; index < padded_count; ++index) {
            size_t start = index >= model->order - 1U ? index - (model->order - 1U) : 0U;
            double probability = token_probability(model, padded[index], padded + start, index - start);
            if (!isfinite(probability) || probability <= 0.0) {
                free(padded);
                dreamco_training_batch_destroy(batch);
                return 0;
            }
            negative_log_likelihood -= log(probability);
            sample_count++;
        }
        free(padded);
    }
    dreamco_training_batch_destroy(batch);
    if (sample_count == 0U) return 0;
    memset(metric, 0, sizeof(*metric));
    (void)snprintf(metric->metric_name, sizeof(metric->metric_name), "%s", "perplexity");
    (void)snprintf(metric->suite_id, sizeof(metric->suite_id), "%s", suite_id);
    (void)snprintf(metric->split_id, sizeof(metric->split_id), "%s", split_id);
    (void)snprintf(metric->split_role, sizeof(metric->split_role), "%s", "private_holdout");
    metric->value = exp(negative_log_likelihood / (double)sample_count);
    metric->minimize = 1;
    metric->sample_count = sample_count;
    return isfinite(metric->value);
}

static int entry_compare(const void *left, const void *right) {
    const dc_ngram_entry *a = (const dc_ngram_entry *)left;
    const dc_ngram_entry *b = (const dc_ngram_entry *)right;
    int context_order = strcmp(a->context, b->context);
    return context_order != 0 ? context_order : strcmp(a->token, b->token);
}

static int string_compare(const void *left, const void *right) {
    const char *const *a = (const char *const *)left;
    const char *const *b = (const char *const *)right;
    return strcmp(*a, *b);
}

static void sha256_hex(const unsigned char *bytes, size_t length, char output[65]) {
    unsigned char digest[SHA256_DIGEST_LENGTH];
    size_t index;
    SHA256(bytes, length, digest);
    for (index = 0; index < SHA256_DIGEST_LENGTH; ++index) {
        (void)snprintf(output + (index * 2U), 3U, "%02x", digest[index]);
    }
    output[64] = '\0';
}

static int export_checkpoint(void *context, const char *staging_path,
                             dreamco_checkpoint_manifest *manifest) {
    dreamco_ngram_model *model = (dreamco_ngram_model *)context;
    json_object *root = NULL, *vocabulary = NULL, *counts = NULL;
    json_object *row = NULL;
    char **sorted_vocabulary = NULL;
    dc_ngram_entry *sorted_entries = NULL;
    const char *serialized;
    size_t index, length;
    int descriptor = -1, success = 0, created_file = 0;
    if (model == NULL || !model->trained || staging_path == NULL || manifest == NULL) return 0;
    root = json_object_new_object();
    vocabulary = json_object_new_array();
    counts = json_object_new_array();
    if (root == NULL || vocabulary == NULL || counts == NULL) goto cleanup;
    sorted_vocabulary = (char **)calloc(model->vocabulary_count, sizeof(char *));
    sorted_entries = (dc_ngram_entry *)calloc(model->entry_count, sizeof(dc_ngram_entry));
    if ((model->vocabulary_count > 0U && sorted_vocabulary == NULL) ||
        (model->entry_count > 0U && sorted_entries == NULL)) goto cleanup;
    for (index = 0; index < model->vocabulary_count; ++index) sorted_vocabulary[index] = model->vocabulary[index];
    qsort(sorted_vocabulary, model->vocabulary_count, sizeof(char *), string_compare);
    for (index = 0; index < model->vocabulary_count; ++index) {
        json_object_array_add(vocabulary, json_object_new_string(sorted_vocabulary[index]));
    }
    for (index = 0; index < model->entry_count; ++index) sorted_entries[index] = model->entries[index];
    qsort(sorted_entries, model->entry_count, sizeof(dc_ngram_entry), entry_compare);
    for (index = 0; index < model->entry_count; ++index) {
        row = json_object_new_object();
        if (row == NULL) goto cleanup;
        json_object_object_add(row, "context", json_object_new_string(sorted_entries[index].context));
        json_object_object_add(row, "next_token", json_object_new_string(sorted_entries[index].token));
        json_object_object_add(row, "count", json_object_new_int64((int64_t)sorted_entries[index].count));
        json_object_array_add(counts, row);
        row = NULL;
    }
    json_object_object_add(root, "schema", json_object_new_string("dreamco.ngram_markov_checkpoint.v1"));
    json_object_object_add(root, "strategy_id", json_object_new_string("higher_order_markov_ngram"));
    json_object_object_add(root, "order", json_object_new_int64((int64_t)model->order));
    json_object_object_add(root, "alpha", json_object_new_double(model->alpha));
    json_object_object_add(root, "vocabulary", vocabulary);
    vocabulary = NULL;
    json_object_object_add(root, "counts", counts);
    counts = NULL;
    serialized = json_object_to_json_string_ext(root, JSON_C_TO_STRING_PLAIN | JSON_C_TO_STRING_NOSLASHESCAPE);
    if (serialized == NULL) goto cleanup;
    length = strlen(serialized);
    descriptor = open(staging_path, O_WRONLY | O_CREAT | O_EXCL, 0600);
    if (descriptor < 0) goto cleanup;
    created_file = 1;
    {
        size_t written = 0U;
        while (written < length) {
            ssize_t amount = write(descriptor, serialized + written, length - written);
            if (amount <= 0) goto cleanup;
            written += (size_t)amount;
        }
    }
    if (fsync(descriptor) != 0) goto cleanup;
    if (close(descriptor) != 0) {
        descriptor = -1;
        goto cleanup;
    }
    descriptor = -1;
    memset(manifest, 0, sizeof(*manifest));
    (void)snprintf(manifest->strategy_id, sizeof(manifest->strategy_id), "%s", "higher_order_markov_ngram");
    (void)snprintf(manifest->artifact_path, sizeof(manifest->artifact_path), "%s", staging_path);
    sha256_hex((const unsigned char *)serialized, length, manifest->sha256);
    manifest->byte_count = length;
    success = 1;

cleanup:
    if (descriptor >= 0) close(descriptor);
    if (!success && created_file) unlink(staging_path);
    if (row != NULL) json_object_put(row);
    if (vocabulary != NULL) json_object_put(vocabulary);
    if (counts != NULL) json_object_put(counts);
    if (root != NULL) json_object_put(root);
    free(sorted_vocabulary);
    free(sorted_entries);
    return success;
}

int dreamco_ngram_strategy_init(dreamco_ngram_model **model_out, size_t order,
                                double alpha, dreamco_training_strategy *strategy) {
    dreamco_ngram_model *model;
    if (model_out == NULL || strategy == NULL || order == 0U || order > 64U ||
        !isfinite(alpha) || alpha <= 0.0) return 0;
    model = (dreamco_ngram_model *)calloc(1U, sizeof(*model));
    if (model == NULL) return 0;
    model->order = order;
    model->alpha = alpha;
    strategy->strategy_id = "higher_order_markov_ngram";
    strategy->college_id = "college_0_statistical";
    strategy->context = model;
    strategy->prepare_data = prepare_data;
    strategy->train_step = train_step;
    strategy->evaluate = evaluate;
    strategy->export_checkpoint = export_checkpoint;
    *model_out = model;
    return 1;
}

void dreamco_ngram_strategy_destroy(dreamco_ngram_model *model) {
    size_t index;
    if (model == NULL) return;
    for (index = 0; index < model->vocabulary_count; ++index) free(model->vocabulary[index]);
    free(model->vocabulary);
    for (index = 0; index < model->entry_count; ++index) {
        free(model->entries[index].context);
        free(model->entries[index].token);
    }
    free(model->entries);
    free(model);
}
