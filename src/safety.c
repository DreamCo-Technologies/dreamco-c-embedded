#include "dreamco/safety.h"
#include <limits.h>
#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/hmac.h>
#include <string.h>
static int interlocks_ok(dreamco_interlocks i) { return i.emergency_stop_clear && i.limits_clear && i.operator_present; }
dreamco_state dreamco_transition(dreamco_state current, dreamco_state requested, dreamco_interlocks i, int reset_fault) {
    if (!interlocks_ok(i)) return DREAMCO_FAULT;
    if (current == DREAMCO_FAULT) return reset_fault && requested == DREAMCO_DISARMED ? DREAMCO_DISARMED : DREAMCO_FAULT;
    if (requested == DREAMCO_FAULT) return DREAMCO_FAULT;
    if (requested == DREAMCO_ARMED && current == DREAMCO_DISARMED) return DREAMCO_ARMED;
    if (requested == DREAMCO_DISARMED) return DREAMCO_DISARMED;
    return current;
}
int32_t dreamco_safe_output(dreamco_state state, int32_t requested, dreamco_interlocks i) {
    return state == DREAMCO_ARMED && interlocks_ok(i) ? requested : 0;
}
int dreamco_verify_envelope_hmac(const uint8_t *payload, size_t payload_len, const uint8_t *key, size_t key_len, const uint8_t *signature, size_t signature_len) {
    unsigned char digest[EVP_MAX_MD_SIZE]; unsigned int digest_len = 0;
    if (!payload || !key || !signature || key_len == 0 || key_len > INT_MAX || signature_len != 32) return 0;
    if (!HMAC(EVP_sha256(), key, (int)key_len, payload, payload_len, digest, &digest_len)) return 0;
    return digest_len == 32 && CRYPTO_memcmp(digest, signature, 32) == 0;
}
