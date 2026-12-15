#pragma once
#include <array>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <vector>
#ifdef _MSC_VER
#include <intrin.h>
#endif

// Dijkstra queue for finite nonnegative costs. New keys must be >= the
// last extracted cost. Equal costs need no secondary ordering by node.
class DoubleRadixHeap {
public:
    struct Entry { double cost; int node; };

    bool empty() const { return count==0; }

    void push(double cost,int node) {
        assert(std::isfinite(cost) && cost>=last);
        buckets[bucketIndex(cost)].push_back({cost,node});
        ++count;
    }

    Entry popMin() {
        assert(!empty());
        if(buckets[0].empty()) refill();
        Entry result=buckets[0].back();
        buckets[0].pop_back();
        --count;
        return result;
    }

private:
    double last=0;
    std::size_t count=0;
    std::array<std::vector<Entry>,65> buckets;

    // Nonnegative IEEE 754 doubles sort like their unsigned bit patterns.
    static std::uint64_t bits(double cost) {
        static_assert(std::numeric_limits<double>::is_iec559 && sizeof(double)==8);
        if(cost==0) return 0; // Canonicalize -0.0.
        std::uint64_t key;
        std::memcpy(&key,&cost,sizeof key);
        return key;
    }

    int bucketIndex(double cost) const {
        const auto diff=bits(cost)^bits(last);
        if(!diff) return 0;
#ifdef _MSC_VER
        unsigned long highest;
        _BitScanReverse64(&highest,diff);
        return int(highest)+1;
#else
        return 64-__builtin_clzll(diff);
#endif
    }

    void refill() {
        int i=1;
        while(buckets[i].empty()) ++i;
        auto& source=buckets[i];
        last=source.front().cost;
        for(const auto& entry:source)
            if(entry.cost<last) last=entry.cost;

        // The new minimum shares the source prefix. Every entry moves to
        // a strictly lower bucket, so appending cannot invalidate source.
        for(const auto& entry:source)
            buckets[bucketIndex(entry.cost)].push_back(entry);
        source.clear();
    }
};
