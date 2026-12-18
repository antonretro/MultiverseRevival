#include <stdint.h>
#include <stdlib.h>

void juice_random(void *buf, size_t size) { arc4random_buf(buf, size); }
uint32_t juice_rand32(void) { return arc4random(); }
uint64_t juice_rand64(void) {
    uint64_t n;
    arc4random_buf(&n,sizeof(n));
    return n;
}
void juice_random_str64(char *buf, size_t size) {
    static const char alphabet[]="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    if (!size) return;
    arc4random_buf(buf,size-1);
    for (size_t i=0;i+1<size;++i) buf[i]=alphabet[(unsigned char)buf[i]&63];
    buf[size-1]=0;
}
