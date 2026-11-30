#pragma once

#include <openssl/evp.h>

#include <algorithm>
#include <cstddef>
#include <stdexcept>
#include <string>

namespace app {

constexpr std::size_t kChunkSize = 64 * 1024;

// Keep only the base name, so a client can never write outside the output dir.
inline std::string safe_name(std::string raw) {
    if (raw.find('\0') != std::string::npos) {
        return "";
    }
    std::replace(raw.begin(), raw.end(), '\\', '/');
    const std::size_t pos = raw.find_last_of('/');
    std::string base = (pos == std::string::npos) ? raw : raw.substr(pos + 1);
    if (base.empty() || base == "." || base == ".." || base.size() > 255) {
        return "";
    }
    return base;
}

// Incremental SHA-256 on top of the OpenSSL EVP API.
class Sha256 {
public:
    Sha256() : ctx_(EVP_MD_CTX_new()) {
        if (!ctx_ || EVP_DigestInit_ex(ctx_, EVP_sha256(), nullptr) != 1) {
            EVP_MD_CTX_free(ctx_);
            throw std::runtime_error("cannot initialise SHA-256");
        }
    }

    ~Sha256() { EVP_MD_CTX_free(ctx_); }

    Sha256(const Sha256&) = delete;
    Sha256& operator=(const Sha256&) = delete;

    void update(const void* data, std::size_t len) {
        if (len != 0 && EVP_DigestUpdate(ctx_, data, len) != 1) {
            throw std::runtime_error("cannot update SHA-256");
        }
    }

    std::string finalize() {
        unsigned char digest[EVP_MAX_MD_SIZE];
        unsigned int len = 0;
        if (EVP_DigestFinal_ex(ctx_, digest, &len) != 1) {
            throw std::runtime_error("cannot finalise SHA-256");
        }
        static constexpr char kHex[] = "0123456789abcdef";
        std::string hex;
        for (unsigned int i = 0; i < len; ++i) {
            hex += kHex[digest[i] >> 4];
            hex += kHex[digest[i] & 0x0F];
        }
        return hex;
    }

private:
    EVP_MD_CTX* ctx_;
};

}  // namespace app
