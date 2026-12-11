#include "ring_buffer.h"
#include <stdio.h>

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "check failed at %s:%d: %s\n", __FILE__, __LINE__, #condition); \
        return 1; \
    } \
} while (0)

int main(void) {
    uint8_t storage[2] = {0U, 0U};
    uint8_t value = 0U;
    dreamco_ring_t ring;

    CHECK(dreamco_ring_init(&ring, storage, 2U));
    CHECK(dreamco_ring_is_valid(&ring));
    CHECK(dreamco_ring_capacity(&ring) == 2U);
    CHECK(dreamco_ring_size(&ring) == 0U);
    CHECK(!dreamco_ring_pop(&ring, &value));
    CHECK(dreamco_ring_push(&ring, 7U));
    CHECK(dreamco_ring_push(&ring, 9U));
    CHECK(!dreamco_ring_push(&ring, 11U));
    CHECK(dreamco_ring_pop(&ring, &value) && value == 7U);
    CHECK(dreamco_ring_push(&ring, 11U));
    CHECK(dreamco_ring_pop(&ring, &value) && value == 9U);
    CHECK(dreamco_ring_pop(&ring, &value) && value == 11U);
    CHECK(!dreamco_ring_pop(&ring, &value));
    CHECK(!dreamco_ring_pop(&ring, NULL));
    CHECK(dreamco_ring_push(&ring, 13U));
    dreamco_ring_clear(&ring);
    CHECK(dreamco_ring_size(&ring) == 0U);
    CHECK(!dreamco_ring_init(&ring, storage, 0U));
    CHECK(!dreamco_ring_is_valid(&ring));
    CHECK(!dreamco_ring_init(NULL, storage, 2U));
    CHECK(!dreamco_ring_init(&ring, NULL, 2U));
    return 0;
}
