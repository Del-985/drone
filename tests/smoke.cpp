#include "version.hpp"
static_assert(foundation::major == 0);
int main() { return foundation::minor == 1 ? 0 : 1; }
