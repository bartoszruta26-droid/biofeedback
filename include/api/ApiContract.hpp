#pragma once

namespace biofeedback::api {
// API implementation version (distinct from the /api/v1 route version).
inline constexpr char kApiVersion[] = "0.3.0";
inline constexpr int kAccessTokenLength = 64;

constexpr bool isAsciiHex(unsigned int c) noexcept {
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') ||
           (c >= 'A' && c <= 'F');
}
} // namespace biofeedback::api
