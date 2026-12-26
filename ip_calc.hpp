#pragma once
#include <bit>
#include <charconv>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ipcalc {

struct Network {
    std::uint32_t address; // адреса мережі (біти хоста обнулено)
    int prefix;            // довжина префікса (CIDR)
};

struct Subnet {
    std::uint32_t network;
    std::uint32_t first_host;
    std::uint32_t last_host;
    std::uint32_t broadcast;
};

inline std::uint32_t prefix_to_mask(int prefix) {
    return prefix == 0 ? 0u : (~0u << (32 - prefix));
}

// Перетворює маску у префікс. Маска має бути суцільною: спочатку одиниці, потім нулі
inline std::optional<int> mask_to_prefix(std::uint32_t mask) {
    int prefix = std::popcount(mask);
    if (prefix_to_mask(prefix) != mask) {
        return std::nullopt;
    }
    return prefix;
}

inline std::optional<int> parse_number(std::string_view text, int min_value, int max_value) {
    if (text.empty()) {
        return std::nullopt;
    }
    int value = 0;
    auto [ptr, ec] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (ec != std::errc() || ptr != text.data() + text.size() ||
        value < min_value || value > max_value) {
        return std::nullopt;
    }
    return value;
}

// Розбирає IPv4-адресу вигляду a.b.c.d у 32-бітне число
inline std::optional<std::uint32_t> parse_ipv4(std::string_view text) {
    std::uint32_t result = 0;
    std::size_t pos = 0;
    for (int i = 0; i < 4; ++i) {
        std::size_t end = text.find('.', pos);
        bool last = (i == 3);
        if (last == (end != std::string_view::npos)) {
            return std::nullopt; // забагато або замало крапок
        }
        std::string_view part = last ? text.substr(pos) : text.substr(pos, end - pos);
        if (part.size() > 3) {
            return std::nullopt;
        }
        auto value = parse_number(part, 0, 255);
        if (!value) {
            return std::nullopt;
        }
        result = (result << 8) | static_cast<std::uint32_t>(*value);
        if (!last) {
            pos = end + 1;
        }
    }
    return result;
}

// Розбирає запис вигляду 10.0.0.0/22
inline std::optional<Network> parse_cidr(std::string_view text) {
    std::size_t slash = text.find('/');
    if (slash == std::string_view::npos) {
        return std::nullopt;
    }
    auto address = parse_ipv4(text.substr(0, slash));
    auto prefix = parse_number(text.substr(slash + 1), 0, 32);
    if (!address || !prefix) {
        return std::nullopt;
    }
    return Network{*address & prefix_to_mask(*prefix), *prefix};
}

// Нова маска: число (26), запис з косою рискою (/26) або класична маска (255.255.255.192)
inline std::optional<int> parse_new_prefix(std::string_view text) {
    if (text.find('.') != std::string_view::npos) {
        auto mask = parse_ipv4(text);
        if (!mask) {
            return std::nullopt;
        }
        return mask_to_prefix(*mask);
    }
    if (!text.empty() && text.front() == '/') {
        text.remove_prefix(1);
    }
    return parse_number(text, 0, 32);
}

inline std::string to_string(std::uint32_t ip) {
    return std::to_string(ip >> 24) + "." + std::to_string((ip >> 16) & 0xFF) + "." +
           std::to_string((ip >> 8) & 0xFF) + "." + std::to_string(ip & 0xFF);
}

// Кількість робочих адрес у підмережі: 2^(32 - префікс) - 2 (мінус мережа і broadcast)
inline std::uint64_t hosts_per_subnet(int prefix) {
    return (1ULL << (32 - prefix)) - 2;
}

// Розбиває мережу на підмережі з новою довжиною префікса
inline std::vector<Subnet> split(const Network &net, int new_prefix) {
    std::uint64_t count = 1ULL << (new_prefix - net.prefix);
    std::uint64_t size = 1ULL << (32 - new_prefix);

    std::vector<Subnet> result;
    result.reserve(static_cast<std::size_t>(count));
    for (std::uint64_t i = 0; i < count; ++i) {
        std::uint32_t network = net.address + static_cast<std::uint32_t>(i * size);
        std::uint32_t broadcast = network + static_cast<std::uint32_t>(size - 1);
        result.push_back({network, network + 1, broadcast - 1, broadcast});
    }
    return result;
}

} // namespace ipcalc