/* RE-BIN-001: strict C11 binary telemetry frame decoder. */
#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

int main(void) {
    char input[128];
    unsigned int bytes[6];
    if (fgets(input, sizeof(input), stdin) == NULL) return 2;
    char compact[13];
    size_t n = 0;
    for (size_t i = 0; input[i] != '\0'; ++i) {
        if (isspace((unsigned char)input[i])) continue;
        if (n >= 12) return 2;
        compact[n++] = input[i];
    }
    if (n != 12) return 2;
    compact[n] = '\0';
    for (size_t i = 0; i < 6; ++i) {
        unsigned int value = 0;
        char pair[3] = {compact[i * 2], compact[i * 2 + 1], '\0'};
        char extra = '\0';
        if (sscanf(pair, "%2x%c", &value, &extra) != 1 || value > 255U) return 2;
        bytes[i] = value;
    }
    if (bytes[0] != 0x44U || bytes[1] != 0x43U) return 2;
    const unsigned int payload_len = (bytes[4] << 8U) | bytes[5];
    (void)printf("{\"magic\":\"DC\",\"division_id\":%u,\"status\":%u,\"payload_len\":%u}\n",
                 bytes[2], bytes[3], payload_len);
    return 0;
}
