/* VC-INDEX-001: deterministic three-dimensional cosine top-k indexer. */
#define _POSIX_C_SOURCE 200809L
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { char id[128]; double score; } Entry;

static int compare_entries(const void *left, const void *right) {
    const Entry *a = (const Entry *)left;
    const Entry *b = (const Entry *)right;
    if (a->score > b->score) return -1;
    if (a->score < b->score) return 1;
    return strcmp(a->id, b->id);
}

int main(void) {
    char line[4096];
    int dim = 0, k = 0;
    if (fgets(line, sizeof(line), stdin) == NULL || sscanf(line, "%d %d", &dim, &k) != 2 || dim != 3 || k < 1) return 2;
    double query[3];
    if (fgets(line, sizeof(line), stdin) == NULL || sscanf(line, "%lf %lf %lf", &query[0], &query[1], &query[2]) != 3) return 2;
    const double qnorm = sqrt(query[0]*query[0] + query[1]*query[1] + query[2]*query[2]);
    size_t count = 0, capacity = 128;
    Entry *entries = (Entry *)malloc(capacity * sizeof(Entry));
    if (entries == NULL) return 2;
    while (fgets(line, sizeof(line), stdin) != NULL) {
        char id[128];
        double v[3];
        if (sscanf(line, "%127s %lf %lf %lf", id, &v[0], &v[1], &v[2]) != 4) { free(entries); return 2; }
        const double norm = sqrt(v[0]*v[0] + v[1]*v[1] + v[2]*v[2]);
        const double dot = query[0]*v[0] + query[1]*v[1] + query[2]*v[2];
        const double score = (qnorm == 0.0 || norm == 0.0) ? 0.0 : dot / (qnorm * norm);
        if (count == capacity) {
            capacity *= 2;
            Entry *grown = (Entry *)realloc(entries, capacity * sizeof(Entry));
            if (grown == NULL) { free(entries); return 2; }
            entries = grown;
        }
        (void)snprintf(entries[count].id, sizeof(entries[count].id), "%s", id);
        entries[count].score = score;
        ++count;
    }
    qsort(entries, count, sizeof(Entry), compare_entries);
    if ((size_t)k > count) k = (int)count;
    (void)printf("[");
    for (int i = 0; i < k; ++i) {
        if (i != 0) (void)printf(",");
        (void)printf("{\"id\":\"%s\",\"score\":%.6f}", entries[i].id, entries[i].score);
    }
    (void)printf("]\n");
    free(entries);
    return 0;
}
