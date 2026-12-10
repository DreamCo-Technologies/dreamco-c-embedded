#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

typedef struct {
    char id[64];
    double score;
} Result;

static int compare_results(const void *left, const void *right) {
    const Result *a = (const Result *)left;
    const Result *b = (const Result *)right;
    if (a->score > b->score) return -1;
    if (a->score < b->score) return 1;
    return strcmp(a->id, b->id);
}

int main(void) {
    int dimension = 0, top_k = 0;
    if (scanf("%d %d", &dimension, &top_k) != 2 ||
        dimension < 1 || dimension > 64 || top_k < 1) return 2;

    double query[64], query_norm_sq = 0.0;
    for (int i = 0; i < dimension; ++i) {
        if (scanf("%lf", &query[i]) != 1) return 2;
        query_norm_sq += query[i] * query[i];
    }
    const double query_norm = sqrt(query_norm_sq);

    size_t capacity = 1024, count = 0;
    Result *rows = (Result *)malloc(capacity * sizeof(Result));
    if (!rows) return 3;
    char identifier[64];
    while (scanf("%63s", identifier) == 1) {
        double dot = 0.0, norm_sq = 0.0;
        for (int i = 0; i < dimension; ++i) {
            double value = 0.0;
            if (scanf("%lf", &value) != 1) { free(rows); return 2; }
            dot += query[i] * value;
            norm_sq += value * value;
        }
        if (count == capacity) {
            capacity *= 2;
            Result *grown = (Result *)realloc(rows, capacity * sizeof(Result));
            if (!grown) { free(rows); return 3; }
            rows = grown;
        }
        strcpy(rows[count].id, identifier);
        const double norm = sqrt(norm_sq);
        rows[count].score = (norm == 0.0 || query_norm == 0.0) ? 0.0 : dot / (query_norm * norm);
        ++count;
    }

    qsort(rows, count, sizeof(Result), compare_results);
    printf("[");
    size_t limit = (size_t)top_k < count ? (size_t)top_k : count;
    for (size_t i = 0; i < limit; ++i) {
        if (i) printf(",");
        printf("{\"id\":\"%s\",\"score\":%.6f}", rows[i].id, rows[i].score);
    }
    printf("]\n");
    free(rows);
    return 0;
}
