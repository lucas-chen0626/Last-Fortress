#include "DoubleRadixHeap.hpp"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <iostream>
#include <limits>
#include <map>
#include <random>
#include <vector>

namespace {
void checkOrder(std::vector<double> costs) {
    DoubleRadixHeap heap;
    assert(heap.empty());
    for(int i=0;i<int(costs.size());++i) heap.push(costs[i],i);
    auto sorted=costs;
    std::sort(sorted.begin(),sorted.end());
    std::vector<bool> seen(costs.size());
    for(double expected:sorted) {
        assert(!heap.empty());
        auto [cost,node]=heap.popMin();
        assert(cost==expected && costs.at(node)==cost && !seen[node]);
        seen[node]=true;
    }
    assert(heap.empty());
}

void dynamicInsertions() {
    DoubleRadixHeap heap;
    heap.push(15,0);
    heap.push(8,1);
    heap.push(9,2);
    assert(heap.popMin().node==1); // Redistribute the original bucket.
    heap.push(8,3);
    heap.push(8.5,4);
    assert(heap.popMin().node==3);
    assert(heap.popMin().node==4);
    assert(heap.popMin().node==2);
    heap.push(16,5);
    assert(heap.popMin().node==0);
    assert(heap.popMin().node==5 && heap.empty());

    // Compare against an ordered container without requiring a tie order.
    std::mt19937 rng(19);
    std::multimap<double,int> reference;
    double last=16;
    int id=0;
    for(int step=0;step<6000;++step) {
        int additions=step<3000 ? 2 : 0;
        for(int j=0;j<additions;++j) {
            double cost=last+(rng()%4096)/16.;
            heap.push(cost,id);
            reference.emplace(cost,id++);
        }
        auto [cost,node]=heap.popMin();
        assert(cost==reference.begin()->first);
        auto range=reference.equal_range(cost);
        auto it=std::find_if(range.first,range.second,[&](auto e){return e.second==node;});
        assert(it!=range.second);
        reference.erase(it);
        last=cost;
    }
    assert(heap.empty() && reference.empty());
}
}

void testRadixHeap() {
    using Limits=std::numeric_limits<double>;
    checkOrder({0.,-0.,3.,3.,0.,9.,3.,9.});
    checkOrder({Limits::max(),Limits::min(),Limits::denorm_min(),0.,
                std::nextafter(2.,3.),2.,std::nextafter(2.,1.),
                std::nextafter(1.,0.),1.,std::nextafter(1.,2.)});
    dynamicInsertions();
    std::cout<<"Double Radix Heap checks passed\n";
}
