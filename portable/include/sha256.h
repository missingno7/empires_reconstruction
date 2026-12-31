/* sha256.h -- tiny public-domain-style SHA-256, used only by portable
 * tests to check decoded records against portable/tests/fixtures/
 * resource_golden.json.  Not part of the game/runtime code path.
 */
#ifndef PORTABLE_SHA256_H
#define PORTABLE_SHA256_H

#include <definitive/sha256.h>

static inline void sha256_hex(const void *data, size_t len, char hex_out[65])
{
    static const char digits[] = "0123456789abcdef";
    uint8_t digest[32];
    def_sha256(data, len, digest);
    for (size_t i = 0; i < sizeof digest; ++i) {
        hex_out[2 * i] = digits[digest[i] >> 4];
        hex_out[2 * i + 1] = digits[digest[i] & 15];
    }
    hex_out[64] = '\0';
}

#endif
