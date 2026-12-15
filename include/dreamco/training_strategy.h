#ifndef DREAMCO_TRAINING_STRATEGY_H
#define DREAMCO_TRAINING_STRATEGY_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
    const char *record_id;
    const char *dataset_id;
    const char *split_id;
    const char *text;
} dreamco_training_record;

typedef struct {
    const char *dataset_id;
    const char *manifest_sha256;
    const char *split_id;
    const char *loader_split_id;
    const char *data_plane;
    const char *license_id;
    const char *rights_receipt_sha256;
    const char *provenance_receipt_sha256;
    const char *split_receipt_sha256;
    int rights_verified;
    int provenance_verified;
    int split_hash_verified;
    int is_holdout;
    int training_approved;
} dreamco_verified_dataset_split;

typedef struct {
    dreamco_verified_dataset_split training;
    dreamco_verified_dataset_split private_holdout;
} dreamco_verified_data_binding;

typedef struct dreamco_training_batch dreamco_training_batch;
typedef struct dreamco_ngram_model dreamco_ngram_model;

typedef struct {
    size_t tokens_processed;
    double training_sequences;
} dreamco_training_step_metrics;

typedef struct {
    char metric_name[64];
    double value;
    int minimize;
    char suite_id[128];
    char split_id[128];
    char split_role[32];
    size_t sample_count;
} dreamco_training_metric;

typedef struct {
    char strategy_id[64];
    char artifact_path[512];
    char sha256[65];
    size_t byte_count;
} dreamco_checkpoint_manifest;

typedef struct {
    const char *strategy_id;
    const char *college_id;
    void *context;
    int (*prepare_data)(void *context, const dreamco_training_record *records,
                        size_t record_count, dreamco_training_batch **batch);
    int (*train_step)(void *context, const dreamco_training_batch *batch,
                      dreamco_training_step_metrics *metrics);
    int (*evaluate)(void *context, const dreamco_training_record *holdout_records,
                    size_t record_count, const char *suite_id, const char *split_id,
                    dreamco_training_metric *metric);
    int (*export_checkpoint)(void *context, const char *staging_path,
                             dreamco_checkpoint_manifest *manifest);
} dreamco_training_strategy;

int dreamco_training_validate_split_binding(
    const dreamco_verified_data_binding *binding,
    const dreamco_training_record *training_records, size_t training_count,
    const dreamco_training_record *holdout_records, size_t holdout_count,
    const char *expected_holdout_split_id);

int dreamco_ngram_strategy_init(dreamco_ngram_model **model, size_t order,
                                double alpha, dreamco_training_strategy *strategy);
void dreamco_ngram_strategy_destroy(dreamco_ngram_model *model);
void dreamco_training_batch_destroy(dreamco_training_batch *batch);

#endif
