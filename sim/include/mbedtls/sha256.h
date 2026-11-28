#pragma once
#include <cstddef>
// PC-Simulation: eigene SHA-256-Implementierung (sim/src/sha256.cpp)
int mbedtls_sha256(const unsigned char* input, size_t ilen, unsigned char* output, int is224);
