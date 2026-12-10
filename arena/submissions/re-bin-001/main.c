/* RE-BIN-001: strict C11 binary telemetry frame decoder. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

int main(void) {
    char input[128];
    unsigned int bytes[6];
    if (fgets(input, sizeof(input), stdin) == NULL) return 2;
    size_t n = strcspn(input, "\r\n");
    input[n] = '\0';
    if (n != 12) return 2;
    for (size_t i = 0; i < 6; ++i) {
        unsigned int value = 0;
        char pair[3] = {input[i * 2], input[i * 2 + 1], '\0'};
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
