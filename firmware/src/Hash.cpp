#include "Hash.h"

#include <esp_system.h>

namespace hash {

std::string toHex(const uint8_t* data, size_t size) {
    std::string out;
    out.reserve(size * 2);
    for (size_t i = 0; i < size; i++) {
        out += "0123456789abcdef"[data[i] >> 4];
        out += "0123456789abcdef"[data[i] & 15];
    }
    return out;
}

std::string randomHex(size_t bytes) {
    std::string raw(bytes, '\0');
    esp_fill_random(&raw[0], raw.size());
    return toHex(reinterpret_cast<const uint8_t*>(raw.data()), raw.size());
}

bool sameText(const std::string& a, const std::string& b) {
    if (a.size() != b.size()) return false;
    uint8_t difference = 0;
    for (size_t i = 0; i < a.size(); i++) difference |= a[i] ^ b[i];
    return difference == 0;
}

Sha256::Sha256() {
    mbedtls_md_init(&m_context);
    mbedtls_md_setup(&m_context, mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), 0);
    mbedtls_md_starts(&m_context);
}

void Sha256::add(const void* data, size_t size) {
    mbedtls_md_update(&m_context, static_cast<const uint8_t*>(data), size);
}

std::string Sha256::finish() {
    uint8_t digest[32];
    mbedtls_md_finish(&m_context, digest);
    return toHex(digest, sizeof digest);
}

std::string sha256(const std::string& text) {
    Sha256 sha;
    sha.add(text.data(), text.size());
    return sha.finish();
}

std::string hmacSha256(const std::string& key, const std::string& message) {
    uint8_t mac[32];
    mbedtls_md_hmac(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), reinterpret_cast<const uint8_t*>(key.data()), key.size(),
                    reinterpret_cast<const uint8_t*>(message.data()), message.size(), mac);
    return toHex(mac, sizeof mac);
}

}  // namespace hash
