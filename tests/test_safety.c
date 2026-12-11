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
    const uint8_t canonical[] = "{\"inputs\":{},\"issued_at\":\"2026-12-03T00:00:00Z\",\"objective\":\"cross-language-vector\",\"schema\":\"dreamco.buddy_envelope.v1\",\"target_repository\":\"DreamCo-Technologies/Dreamcobots\",\"task_id\":\"t1\"}";
    const uint8_t shared_signature[32] = {
        0x38, 0x3b, 0x57, 0xf2, 0x71, 0x46, 0x6b, 0xfb,
        0x55, 0x40, 0xdd, 0xaf, 0xce, 0x99, 0x16, 0xc1,
        0x03, 0x79, 0x22, 0x09, 0xd8, 0xd7, 0xc9, 0xc2,
        0x05, 0x36, 0x73, 0xc0, 0x45, 0x5d, 0x6a, 0x9c
    };
    CHECK(dreamco_verify_envelope_hmac(
        canonical, sizeof(canonical) - 1U, key, sizeof(key) - 1U,
        shared_signature, sizeof(shared_signature)
    ) == 1);
    uint8_t altered[sizeof(canonical) - 1U];
    memcpy(altered, canonical, sizeof(altered));
    altered[10] ^= 1U;
    CHECK(dreamco_verify_envelope_hmac(
        altered, sizeof(altered), key, sizeof(key) - 1U,
        shared_signature, sizeof(shared_signature)
    ) == 0);
    return 0;
}
