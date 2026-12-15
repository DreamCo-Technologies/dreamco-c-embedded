#define _POSIX_C_SOURCE 200809L
#include "dreamco/training_strategy.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "check failed at %s:%d: %s\n", __FILE__, __LINE__, #condition); \
        return 1; \
    } \
} while (0)

static dreamco_verified_dataset_split make_split(
    const char *dataset_id, const char *split_id, const char *data_plane,
    const char *license_id, int is_holdout, int training_approved) {
    static const char hash[] = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
    dreamco_verified_dataset_split split;
    memset(&split, 0, sizeof(split));
    split.dataset_id = dataset_id;
    split.manifest_sha256 = hash;
    split.split_id = split_id;
    split.loader_split_id = split_id;
    split.data_plane = data_plane;
    split.license_id = license_id;
    split.rights_receipt_sha256 = hash;
    split.provenance_receipt_sha256 = hash;
    split.split_receipt_sha256 = hash;
    split.rights_verified = 1;
    split.provenance_verified = 1;
    split.split_hash_verified = 1;
    split.is_holdout = is_holdout;
    split.training_approved = training_approved;
    return split;
}

int main(void) {
    dreamco_training_record training[] = {
        {"t1", "train-dataset-v1", "train-v1", "red blue red"},
        {"t2", "train-dataset-v1", "train-v1", "red blue green"}
    };
    dreamco_training_record holdout[] = {
        {"h1", "holdout-dataset-v1", "holdout-v1", "red blue green"}
    };
    dreamco_verified_data_binding binding;
    dreamco_ngram_model *model = NULL;
    dreamco_training_strategy strategy;
    dreamco_training_batch *batch = NULL;
    dreamco_training_step_metrics step;
    dreamco_training_metric metric;
    dreamco_checkpoint_manifest manifest;
    char directory[] = "/tmp/dreamco-c-training-XXXXXX";
    char checkpoint[512];
    struct stat info;

    binding.training = make_split("train-dataset-v1", "train-v1", "licensed_training", "MIT", 0, 1);
    binding.private_holdout = make_split("holdout-dataset-v1", "holdout-v1", "evaluation_only_holdout", "PUBLIC-DOMAIN", 1, 0);
    CHECK(dreamco_training_validate_split_binding(&binding, training, 2U, holdout, 1U, "holdout-v1") == 1);
    CHECK(dreamco_ngram_strategy_init(&model, 2U, 0.1, &strategy) == 1);
    CHECK(strcmp(strategy.strategy_id, "higher_order_markov_ngram") == 0);
    CHECK(strcmp(strategy.college_id, "college_0_statistical") == 0);
    CHECK(strategy.prepare_data(strategy.context, training, 2U, &batch) == 1);
    CHECK(strategy.train_step(strategy.context, batch, &step) == 1);
    CHECK(step.tokens_processed == 6U);
    CHECK(strategy.evaluate(strategy.context, holdout, 1U, "text-v1", "holdout-v1", &metric) == 1);
    CHECK(strcmp(metric.metric_name, "perplexity") == 0);
    CHECK(strcmp(metric.split_role, "private_holdout") == 0);
    CHECK(metric.minimize == 1);
    CHECK(isfinite(metric.value));
    CHECK(metric.sample_count == 4U);

    CHECK(mkdtemp(directory) != NULL);
    CHECK(snprintf(checkpoint, sizeof(checkpoint), "%s/ngram.json", directory) > 0);
    CHECK(strategy.export_checkpoint(strategy.context, checkpoint, &manifest) == 1);
    CHECK(stat(checkpoint, &info) == 0);
    CHECK(info.st_size > 0);
    CHECK(manifest.byte_count == (size_t)info.st_size);
    CHECK(strlen(manifest.sha256) == 64U);
    CHECK(strcmp(manifest.artifact_path, checkpoint) == 0);
    CHECK(strategy.export_checkpoint(strategy.context, checkpoint, &manifest) == 0);
    CHECK(stat(checkpoint, &info) == 0);
    CHECK(info.st_size > 0);

    {
        dreamco_training_record leaked[] = {
            {"t1", "train-dataset-v1", "train-v1", "red blue"},
            {"t1", "holdout-dataset-v1", "holdout-v1", "red green"}
        };
        CHECK(dreamco_training_validate_split_binding(&binding, leaked, 1U, leaked + 1, 1U, "holdout-v1") == 0);
    }

    dreamco_training_batch_destroy(batch);
    dreamco_ngram_strategy_destroy(model);
    CHECK(unlink(checkpoint) == 0);
    CHECK(rmdir(directory) == 0);
    return 0;
}
