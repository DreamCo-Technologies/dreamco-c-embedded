#include "ring_buffer.h"

bool dreamco_ring_is_valid(const dreamco_ring_t *ring) {
    return ring != NULL && ring->data != NULL && ring->capacity > 0U &&
           ring->head < ring->capacity && ring->tail < ring->capacity &&
           ring->count <= ring->capacity;
}

bool dreamco_ring_init(dreamco_ring_t *ring, uint8_t *storage, size_t capacity) {
    if (ring == NULL) return false;
    ring->data = NULL;
    ring->capacity = 0U;
    ring->head = 0U;
    ring->tail = 0U;
    ring->count = 0U;
    if (storage == NULL || capacity == 0U) return false;
    ring->data = storage;
    ring->capacity = capacity;
    return true;
}

size_t dreamco_ring_size(const dreamco_ring_t *ring) {
    return dreamco_ring_is_valid(ring) ? ring->count : 0U;
}

size_t dreamco_ring_capacity(const dreamco_ring_t *ring) {
    return dreamco_ring_is_valid(ring) ? ring->capacity : 0U;
}

bool dreamco_ring_push(dreamco_ring_t *ring, uint8_t value) {
    if (!dreamco_ring_is_valid(ring) || ring->count == ring->capacity) return false;
    ring->data[ring->head] = value;
    ring->head = (ring->head + 1U) % ring->capacity;
    ring->count++;
    return true;
}

bool dreamco_ring_pop(dreamco_ring_t *ring, uint8_t *value) {
    if (!dreamco_ring_is_valid(ring) || value == NULL || ring->count == 0U) return false;
    *value = ring->data[ring->tail];
    ring->tail = (ring->tail + 1U) % ring->capacity;
    ring->count--;
    return true;
}

void dreamco_ring_clear(dreamco_ring_t *ring) {
    if (!dreamco_ring_is_valid(ring)) return;
    ring->head = 0U;
    ring->tail = 0U;
    ring->count = 0U;
}
