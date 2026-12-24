#pragma once
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <bcrypt.h>
#include <array>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <vector>

namespace fs = std::filesystem;

static bool supported(const fs::path& path) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file || file.tellg() <= 0 || file.tellg() > 16000000) return false;
    std::vector<UCHAR> data(static_cast<size_t>(file.tellg()));
    file.seekg(0);
    if (!file.read(reinterpret_cast<char*>(data.data()), data.size())) return false;
    BCRYPT_ALG_HANDLE alg{};
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0)) return false;
    UCHAR digest[32]{};
    auto status = BCryptHash(alg, nullptr, 0, data.data(), data.size(), digest, sizeof digest);
    BCryptCloseAlgorithmProvider(alg, 0);
    std::string hex;
    for (auto byte : digest) {
        constexpr char digits[] = "0123456789abcdef";
        hex += digits[byte >> 4];
        hex += digits[byte & 15];
    }
    return !status && hex == "18db8cae2e2c3975175fb0e36f253b67d9354bae21b08634deeb1276bccbc0e6";
}
