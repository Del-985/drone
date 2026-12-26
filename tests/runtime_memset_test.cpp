#include <stddef.h>
extern "C" void* memset(void*, int, size_t) noexcept;
extern "C" void* memcpy(void*, const void*, size_t) noexcept;
int main() {
    unsigned char bytes[18]{};
    if (memset(bytes + 1, 0x1ab, 16) != bytes+1) return 1;
    if (bytes[0] != 0 || bytes[17] != 0) return 2;
    for (size_t i=1;i<17;++i) if(bytes[i]!=0xab) return 3;
    if (memset(bytes, 0xff, (0)) != bytes || bytes[0] != 0) return 4;
    unsigned char copied[18]{};
    if (memcpy(copied + 1, bytes + 1, 16) != copied + 1) return 5;
    if (copied[0] != 0 || copied[17] != 0) return 6;
    for (size_t i=1;i<17;++i) if(copied[i]!=0xab) return 7;
    if (memcpy(copied, bytes, 0) != copied || copied[0] != 0) return 8;
    return 0;
}
