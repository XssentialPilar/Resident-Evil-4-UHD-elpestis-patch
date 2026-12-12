#pragma once
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <string_view>

namespace prompts {
inline constexpr uint32_t products[] = {
#include "ps-products.inc"
};
inline constexpr uint32_t twinAdapter = 0x08100001;

inline bool knownProduct(uint32_t key)
{
    return std::binary_search(std::begin(products), std::end(products), key);
}

template<class Char> inline unsigned hexWord(const Char* p)
{
    unsigned word = 0;
    for (unsigned i = 0; i < 4; ++i) {
        unsigned c = static_cast<unsigned>(p[i]);
        if (c > 127) return 0;
        if (c >= '0' && c <= '9') c -= '0';
        else if ((c | 32) >= 'a' && (c | 32) <= 'f') c = (c | 32) - 'a' + 10;
        else return 0;
        word = (word << 4) | c;
    }
    return word;
}

inline uint32_t productKey(unsigned vendor, unsigned product)
{
    return vendor && vendor < 0xffff && product && product < 0xffff ? (vendor << 16) | product : 0;
}

// DirectInput formats Data1 as PPPPVVVV. Only HID product GUIDs encode
// a VID/PID here. Driver-specific GUIDs can have the same first word.
inline uint32_t directProduct(const char* guid)
{
    if (!guid) return 0;
    unsigned product = hexWord(guid);
    if (!product) return 0;
    unsigned vendor = hexWord(guid + 4);
    if (!vendor || std::strcmp(guid + 8, "-0000-0000-0000-504944564944") != 0) return 0;
    return productKey(vendor, product);
}

struct ProductList {
    uint32_t ids[64]{};
    unsigned count = 0;

    void parse(std::wstring_view text)
    {
        count = 0;
        while (!text.empty() && count < std::size(ids)) {
            auto split = text.find(L',');
            auto item = text.substr(0, split);
            while (!item.empty() && (item.front() == L' ' || item.front() == L'\t')) item.remove_prefix(1);
            while (!item.empty() && (item.back() == L' ' || item.back() == L'\t')) item.remove_suffix(1);
            if (item.size() == 9 && item[4] == L':') {
                auto id = productKey(hexWord(item.data()), hexWord(item.data() + 5));
                if (id) ids[count++] = id;
            }
            if (split == text.npos) break;
            text.remove_prefix(split + 1);
        }
    }

    bool contains(uint32_t id) const
    {
        return std::find(ids, ids + count, id) != ids + count;
    }
};
}
