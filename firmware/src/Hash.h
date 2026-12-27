#pragma once

#include <mbedtls/md.h>

#include <cstdint>
#include <string>

namespace hash {

std::string toHex(const uint8_t* data, size_t size);
std::string randomHex(size_t bytes);
bool sameText(const std::string& a, const std::string& b);  // in constant time

std::string sha256(const std::string& text);
std::string hmacSha256(const std::string& key, const std::string& message);

class Sha256 {  // for data that arrives in pieces
public:
    Sha256();
    ~Sha256() { mbedtls_md_free(&m_context); }
    Sha256(const Sha256&) = delete;
    Sha256& operator=(const Sha256&) = delete;
    void add(const void* data, size_t size);
    std::string finish();

private:
    mbedtls_md_context_t m_context;
};

}  // namespace hash
