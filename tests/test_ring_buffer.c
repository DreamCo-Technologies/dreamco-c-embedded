#include "ring_buffer.h"
#include <assert.h>
int main(void) {
  uint8_t storage[2], value=0; dreamco_ring_t ring;
  assert(dreamco_ring_init(&ring, storage, 2));
  assert(dreamco_ring_push(&ring, 7)); assert(dreamco_ring_push(&ring, 9));
  assert(!dreamco_ring_push(&ring, 11));
  assert(dreamco_ring_pop(&ring, &value) && value==7);
  assert(dreamco_ring_push(&ring, 11));
  assert(dreamco_ring_pop(&ring, &value) && value==9);
  assert(dreamco_ring_pop(&ring, &value) && value==11);
  assert(!dreamco_ring_pop(&ring, &value));
  assert(!dreamco_ring_init(&ring, storage, 0));
}
