#pragma once

#include <cstddef>
#include <cstdint>

namespace pageforge {

using PageId = int64_t;

class ReplacementPolicy {
public:
    virtual void RecordAccess(PageId p) = 0;
    virtual PageId Evict() = 0;
    virtual void Remove(PageId p) = 0;
    virtual size_t Size() const = 0;
    virtual ~ReplacementPolicy() = default;
};

} // namespace pageforge
