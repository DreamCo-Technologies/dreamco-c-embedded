#include "dreamco/safety.h"
#include <openssl/evp.h>
#include <openssl/hmac.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "check failed at %s:%d: %s\n", __FILE__, __LINE__, #condition); \
        return 1; \
    } \
} while (0)

int main(void) {
    dreamco_interlocks ok = {1, 1, 1};
    dreamco_interlocks unsafe = {0, 1, 1};
    CHECK(dreamco_transition(DREAMCO_DISARMED, DREAMCO_ARMED, ok, 0) == DREAMCO_ARMED);
    CHECK(dreamco_transition(DREAMCO_DISARMED, DREAMCO_ARMED, unsafe, 0) == DREAMCO_FAULT);
    CHECK(dreamco_safe_output(DREAMCO_ARMED, 120, ok) == 120);
    CHECK(dreamco_safe_output(DREAMCO_ARMED, 120, unsafe) == 0);
    CHECK(dreamco_safe_output(DREAMCO_FAULT, 120, ok) == 0);
    CHECK(dreamco_transition(DREAMCO_FAULT, DREAMCO_ARMED, ok, 0) == DREAMCO_FAULT);
    CHECK(dreamco_transition(DREAMCO_FAULT, DREAMCO_DISARMED, ok, 1) == DREAMCO_DISARMED);

    const uint8_t payload[] = "buddy-envelope-v1";
    const uint8_t key[] = "test-key";
    unsigned char mac[EVP_MAX_MD_SIZE];
    unsigned int length = 0;
    CHECK(HMAC(EVP_sha256(), key, (int)strlen((const char *)key),
               payload, sizeof(payload) - 1U, mac, &length) != NULL);
    CHECK(dreamco_verify_envelope_hmac(payload, sizeof(payload) - 1U,
                                       key, sizeof(key) - 1U, mac, length) == 1);
    mac[0] ^= 1U;
    CHECK(dreamco_verify_envelope_hmac(payload, sizeof(payload) - 1U,
                                       key, sizeof(key) - 1U, mac, length) == 0);
    return 0;
}
