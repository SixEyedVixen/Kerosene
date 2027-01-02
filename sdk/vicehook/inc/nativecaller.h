// ViceHook SDK: typed native invocation on top of nativeInit/Push/Call.
#pragma once
#include <cstdint>
#include <cstring>
#include <type_traits>
#include "main.h"

namespace vh {

template <typename T>
inline void push(const T& v) {
    static_assert(sizeof(T) <= 16, "an argument is one or two cells");
    if constexpr (std::is_same_v<T, bool>) {
        nativePush64(v ? 1 : 0);
    } else if constexpr (sizeof(T) <= 8) {
        uint64_t c = 0;
        std::memcpy(&c, &v, sizeof(T));
        nativePush64(c);
    } else {
        uint64_t c[2] = {0, 0};
        std::memcpy(c, &v, sizeof(T));
        nativePush64(c[0]);
        nativePush64(c[1]);
    }
}

template <typename R, typename... A>
inline R invoke(uint64_t id, A... args) {
    nativeInit(id);
    (push(args), ...);
    uint64_t* ret = nativeCall();
    if constexpr (!std::is_void_v<R>) {
        R out{};
        if constexpr (std::is_same_v<R, bool>) {
            out = (ret[0] & 0xFF) != 0;
        } else {
            std::memcpy(&out, ret, sizeof(R));
        }
        return out;
    }
}

// A model's key has 64 bits, a Hash has 32. natives.h has the natives that take such a key twice: with Hash, and as a
// template that only a 64-bit number picks, so the key goes in whole.
template <typename K>
inline constexpr bool isKey = sizeof(K) == 8 && (std::is_integral_v<K> || std::is_enum_v<K>);

template <typename... K>
using Keys = std::enable_if_t<(isKey<K> || ...) && (std::is_convertible_v<K, Hash> && ...), int>;

// The cell of such an argument. A 32-bit hash goes in as a Hash does, also one that was made negative on its way into
// a 64-bit number.
template <typename K>
inline uint64_t keyCell(const K& v) {
    if constexpr (isKey<K>) {
        const int64_t n = static_cast<int64_t>(v);
        return n >= INT32_MIN && n <= INT64_C(0xFFFFFFFF) ? static_cast<uint32_t>(n) : static_cast<uint64_t>(n);
    } else {
        return static_cast<Hash>(v);
    }
}

}  // namespace vh
