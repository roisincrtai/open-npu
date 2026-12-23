#pragma once
// Open-NPU v0.1 functional model. All architectural addresses denote bytes.
#include <algorithm>
#include <array>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using Bytes = std::vector<uint8_t>;
using Address = uint64_t;

void require(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

uint32_t word(const Bytes& data, Address p) {
    uint32_t value = 0;
    for (unsigned i = 0; i < 4; ++i)
        value |= uint32_t(data[p + i]) << (8 * i);
    return value;
}

void put_word(Bytes& data, Address p, uint32_t value) {
    for (unsigned i = 0; i < 4; ++i)
        data[p + i] = static_cast<uint8_t>(value >> (8 * i));
}

int signed_byte(uint8_t x) {
    return x < 128 ? x : int(x) - 256;
}

uint8_t requantize(uint32_t bits, unsigned shift) {
    // Round the absolute magnitude, including the magnitude of INT32_MIN.
    const bool negative = bits >> 31;
    const uint32_t magnitude = negative ? 0u - bits : bits;
    int64_t q = magnitude >> shift;
    if (shift) {
        const uint32_t half = 1u << (shift - 1);
        const uint32_t remainder = magnitude & ((1u << shift) - 1);
        if (remainder > half || (remainder == half && (q & 1))) ++q;
    }
    return static_cast<uint8_t>(std::clamp<int64_t>(negative ? -q : q, -128, 127));
}

struct Span {
    Address begin, end;
    bool overlaps(Span other) const {
        return begin < other.end && other.begin < end;
    }
};

Span checked(const Bytes& mem, Address start, Address count, unsigned width = 1) {
    require(start % width == 0, "unaligned word");
    // Check element count before scaling to bytes. Dimensions are 32-bit.
    require(count && start <= mem.size() && count <= (mem.size() - start) / width,
            "invalid memory range");
    return {start, start + count * width};
}

void execute(const Bytes& queue, size_t pc, Bytes& host, Bytes& local) {
    std::array<Address, 8> fields{};
    for (size_t i = 0; i < fields.size(); ++i)
        fields[i] = word(queue, pc + 4 * i);
    const auto [op, dst, a, b, m, n, k, shift] = fields;
    switch (op) {
    case 1: // LOAD
    case 2: { // STORE
        require(!(b || n || k || shift), "reserved field");
        auto& source = op == 1 ? host : local;
        auto& target = op == 1 ? local : host;
        checked(source, a, m);
        checked(target, dst, m);
        std::copy_n(source.begin() + a, m, target.begin() + dst);
        break;
    }
    case 3: { // GEMM
        require(!shift, "reserved field");
        const auto lhs = checked(local, a, m * k);
        const auto rhs = checked(local, b, k * n);
        const auto out = checked(local, dst, m * n, 4);
        require(!out.overlaps(lhs) && !out.overlaps(rhs), "GEMM output overlap");
        for (Address i = 0; i < m; ++i) {
            for (Address j = 0; j < n; ++j) {
                uint32_t sum = 0; // unsigned arithmetic defines modulo 2^32
                for (Address t = 0; t < k; ++t)
                    sum += signed_byte(local[a + i*k + t]) * signed_byte(local[b + t*n + j]);
                put_word(local, dst + 4*(i*n + j), sum);
            }
        }
        break;
    }
    case 4: { // ADD broadcast
        require(!(k || shift), "reserved field");
        const auto src = checked(local, a, m * n, 4);
        const auto bias = checked(local, b, n, 4);
        const auto out = checked(local, dst, m * n, 4);
        require((dst == a || !out.overlaps(src)) && !out.overlaps(bias), "ADD output overlap");
        for (Address i = 0; i < m*n; ++i)
            put_word(local, dst + 4*i, word(local, a + 4*i) + word(local, b + 4*(i % n)));
        break;
    }
    case 5: { // REQUANT
        require(!(b || n || k) && shift <= 31, "invalid REQUANT fields");
        const auto src = checked(local, a, m, 4);
        const auto out = checked(local, dst, m);
        require(!out.overlaps(src), "REQUANT output overlap");
        for (Address i = 0; i < m; ++i)
            local[dst + i] = requantize(word(local, a + 4*i), shift);
        break;
    }
    default:
        throw std::runtime_error("unknown opcode");
    }
}
} // namespace
