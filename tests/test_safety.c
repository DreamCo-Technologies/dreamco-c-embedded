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
    const uint8_t canonical[] = "{\"inputs\":{},\"issued_at\":\"2026-12-03T00:00:00Z\",\"objective\":\"cross-language-vector\",\"schema\":\"dreamco.buddy_envelope.v1\",\"target_repository\":\"DreamCo-Technologies/Dreamcobots\",\"task_id\":\"t1\"}";
    const uint8_t shared_signature[32] = {0x38,0x3b,0x57,0xf2,0x71,0x46,0x6b,0xfb,0x55,0x40,0xdd,0xaf,0xce,0x99,0x16,0xc1,0x03,0x79,0x22,0x09,0xd8,0xd7,0xc9,0xc2,0x05,0x36,0x73,0xc0,0x45,0x5d,0x6a,0x9c};
    assert(dreamco_verify_envelope_hmac(canonical,sizeof(canonical)-1,key,sizeof(key)-1,shared_signature,sizeof(shared_signature))==1);
    uint8_t altered[sizeof(canonical)-1]; memcpy(altered,canonical,sizeof(altered)); altered[10]^=1;
    assert(dreamco_verify_envelope_hmac(altered,sizeof(altered),key,sizeof(key)-1,shared_signature,sizeof(shared_signature))==0);
    return 0;
}
