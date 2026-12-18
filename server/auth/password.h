#pragma once
#include <openssl/crypto.h>
#include <openssl/evp.h>

#include <cstddef>
#include <cstdint>
#include <fstream>
#include <string>

// Iterations for real password hashes. OWASP suggests more, but one worker
// thread does every login, so we use 100,000 (explain this in the viva).
const int PASSWORD_ITERATIONS = 100000;

// Fills out[0..len) with random bytes from the operating system.
inline bool randomBytes(uint8_t* out, size_t len) {
    std::ifstream in("/dev/urandom", std::ios::binary);
    if (!in) return false;
    in.read(reinterpret_cast<char*>(out), (std::streamsize)len);
    return (size_t)in.gcount() == len;
}

// PBKDF2-HMAC-SHA256 with a 32-byte result.
inline bool pbkdf2Sha256(const std::string& password, const uint8_t* salt,
                         size_t saltLen, int iterations, uint8_t out[32]) {
    return PKCS5_PBKDF2_HMAC(password.data(), (int)password.size(), salt,
                             (int)saltLen, iterations, EVP_sha256(), 32, out) == 1;
}

// Hash of a user password with its 16-byte salt.
inline bool hashPassword(const std::string& password, const uint8_t salt[16],
                         uint8_t out[32]) {
    return pbkdf2Sha256(password, salt, 16, PASSWORD_ITERATIONS, out);
}

// Constant-time comparison (does not stop at the first different byte).
inline bool sameBytes(const uint8_t* a, const uint8_t* b, size_t n) {
    return CRYPTO_memcmp(a, b, n) == 0;
}
