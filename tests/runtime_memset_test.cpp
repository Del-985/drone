#include <stddef.h>
extern "C" void* memset(void*, int, size_t) noexcept;
int main() {
    unsigned char bytes[18]{};
    if (memset(bytes + 1, 0x1ab, 16) != bytes+1) return 1;
    if (bytes[0] != 0 || bytes[17] != 0) return 2;
    for (size_t i=1;i<17;++i) if(bytes[i]!=0xab) return 3;
    if (memset(bytes, 0xff, (0)) != bytes || bytes[0] != 0) return 4;
    return 0;
}
