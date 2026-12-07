#ifndef DREAMCO_SAFETY_H
#define DREAMCO_SAFETY_H
#include <stddef.h>
#include <stdint.h>
typedef enum { DREAMCO_DISARMED=0, DREAMCO_ARMED=1, DREAMCO_FAULT=2 } dreamco_state;
typedef struct { int emergency_stop_clear; int limits_clear; int operator_present; } dreamco_interlocks;
dreamco_state dreamco_transition(dreamco_state current, dreamco_state requested, dreamco_interlocks interlocks, int reset_fault);
int32_t dreamco_safe_output(dreamco_state state, int32_t requested_output, dreamco_interlocks interlocks);
int dreamco_verify_envelope_hmac(const uint8_t *payload, size_t payload_len, const uint8_t *key, size_t key_len, const uint8_t *signature, size_t signature_len);
#endif
