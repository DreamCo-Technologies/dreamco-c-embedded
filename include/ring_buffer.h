#ifndef DREAMCO_RING_BUFFER_H
#define DREAMCO_RING_BUFFER_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
typedef struct { uint8_t *data; size_t capacity, head, tail, count; } dreamco_ring_t;
bool dreamco_ring_init(dreamco_ring_t *ring, uint8_t *storage, size_t capacity);
bool dreamco_ring_push(dreamco_ring_t *ring, uint8_t value);
bool dreamco_ring_pop(dreamco_ring_t *ring, uint8_t *value);
#endif
