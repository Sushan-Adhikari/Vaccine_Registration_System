// SHA-256, HMAC-SHA-256 and PBKDF2, written from FIPS 180-4, RFC 2104 and RFC 8018.
// Checked against published test vectors in tests/test_main.cpp.
#pragma once
#include <array>
#include <cstdint>
#include <string>

namespace vax::crypto {

using Digest = std::array<std::uint8_t, 32>;

Digest sha256(const std::string& data);
Digest hmac_sha256(const std::string& key, const std::string& data);
Digest pbkdf2(const std::string& password, const std::string& salt, unsigned iterations);

std::string to_hex(const Digest& d);
bool constant_time_equal(const std::string& a, const std::string& b);

}  // namespace vax::crypto
