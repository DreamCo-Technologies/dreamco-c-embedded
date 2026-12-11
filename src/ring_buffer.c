#include "ring_buffer.h"
bool dreamco_ring_init(dreamco_ring_t *r, uint8_t *storage, size_t capacity) {
  if (!r || !storage || capacity == 0U) return false;
  r->data=storage; r->capacity=capacity; r->head=0U; r->tail=0U; r->count=0U; return true;
}
bool dreamco_ring_push(dreamco_ring_t *r, uint8_t value) {
  if (!r || !r->data || r->count == r->capacity) return false;
  r->data[r->head]=value; r->head=(r->head+1U)%r->capacity; r->count++; return true;
}
bool dreamco_ring_pop(dreamco_ring_t *r, uint8_t *value) {
  if (!r || !r->data || !value || r->count == 0U) return false;
  *value=r->data[r->tail]; r->tail=(r->tail+1U)%r->capacity; r->count--; return true;
}
