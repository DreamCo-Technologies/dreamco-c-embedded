#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

int main(void) {
    char hex[64];
    unsigned int bytes[6];
    if (scanf("%63s", hex) != 1 || strlen(hex) != 12) return 2;
    for (int i = 0; i < 6; ++i) {
        if (sscanf(hex + 2 * i, "%2x", &bytes[i]) != 1) return 2;
    }
    if (bytes[0] != 0x44 || bytes[1] != 0x43) return 2;
    unsigned int payload_len = (bytes[4] << 8) | bytes[5];
    printf("{\"magic\":\"DC\",\"division_id\":%u,\"status\":%u,\"payload_len\":%u}\n",
           bytes[2], bytes[3], payload_len);
    return 0;
}
