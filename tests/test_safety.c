#include "dreamco/safety.h"
#include <assert.h>
#include <openssl/evp.h>
#include <openssl/hmac.h>
#include <stdint.h>
#include <string.h>
int main(void) {
    dreamco_interlocks ok = {1,1,1}, unsafe = {0,1,1};
    assert(dreamco_transition(DREAMCO_DISARMED,DREAMCO_ARMED,ok,0)==DREAMCO_ARMED);
    assert(dreamco_transition(DREAMCO_DISARMED,DREAMCO_ARMED,unsafe,0)==DREAMCO_FAULT);
    assert(dreamco_safe_output(DREAMCO_ARMED,120,ok)==120);
    assert(dreamco_safe_output(DREAMCO_ARMED,120,unsafe)==0);
    assert(dreamco_safe_output(DREAMCO_FAULT,120,ok)==0);
    assert(dreamco_transition(DREAMCO_FAULT,DREAMCO_ARMED,ok,0)==DREAMCO_FAULT);
    assert(dreamco_transition(DREAMCO_FAULT,DREAMCO_DISARMED,ok,1)==DREAMCO_DISARMED);
    const uint8_t payload[]="buddy-envelope-v1", key[]="test-key"; unsigned char mac[EVP_MAX_MD_SIZE]; unsigned int len=0;
    assert(HMAC(EVP_sha256(),key,(int)strlen((const char*)key),payload,sizeof(payload)-1,mac,&len)!=0);
    assert(dreamco_verify_envelope_hmac(payload,sizeof(payload)-1,key,sizeof(key)-1,mac,len)==1);
    mac[0]^=1; assert(dreamco_verify_envelope_hmac(payload,sizeof(payload)-1,key,sizeof(key)-1,mac,len)==0);
    return 0;
}
