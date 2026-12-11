#ifndef DREAMCO_RING_BUFFER_H
#define DREAMCO_RING_BUFFER_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
typedef struct {
    uint8_t *data;
    size_t capacity;
    size_t head;
    size_t tail;
    size_t count;
} dreamco_ring_t;
bool dreamco_ring_init(dreamco_ring_t *ring, uint8_t *storage, size_t capacity);
bool dreamco_ring_is_valid(const dreamco_ring_t *ring);
size_t dreamco_ring_size(const dreamco_ring_t *ring);
size_t dreamco_ring_capacity(const dreamco_ring_t *ring);
bool dreamco_ring_push(dreamco_ring_t *ring, uint8_t value);
bool dreamco_ring_pop(dreamco_ring_t *ring, uint8_t *value);
void dreamco_ring_clear(dreamco_ring_t *ring);
#endif
