// Phase 2 verification: pops must come out in non-decreasing frequency order,
// and equal frequencies must come out in creation order.
//
// This is a build-time check, not part of the application. Run it with
//     ctest --test-dir build --output-on-failure
// or execute build/huffman-heap-test.exe directly.

#include <cstdio>
#include <vector>

#include "MinHeap.h"

namespace {

int failures = 0;

void check(bool ok, const char* what) {
    std::printf("%s  %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) {
        ++failures;
    }
}

HuffmanNode* leaf(unsigned char c, long long f) {
    return new HuffmanNode(c, f);
}

}  // namespace

int main() {
    // 1. The plan's Phase 2 check: five frequencies pop sorted.
    {
        MinHeap heap;
        const long long freqs[] = {5, 2, 1, 1, 2};
        for (long long f : freqs) {
            heap.push(leaf('x', f));
        }

        std::vector<long long> popped;
        while (!heap.empty()) {
            popped.push_back(heap.pop().node->freq);
        }

        const std::vector<long long> expected = {1, 1, 2, 2, 5};
        check(popped == expected, "frequencies 5,2,1,1,2 pop as 1,1,2,2,5");
    }

    // 2. Equal frequencies pop oldest first, whatever order they were pushed.
    {
        MinHeap heap;
        HuffmanNode* first = leaf('a', 2);
        HuffmanNode* second = leaf('b', 2);
        HuffmanNode* third = leaf('c', 2);
        heap.push(first);
        heap.push(second);
        heap.push(third);

        const bool ok = heap.pop().node == first &&
                        heap.pop().node == second &&
                        heap.pop().node == third;
        check(ok, "three equal frequencies pop in creation order");
    }

    // 3. A heap property check over 100 pseudo-random frequencies. The seed is
    //    fixed so the run is reproducible.
    {
        MinHeap heap;
        std::vector<HuffmanNode*> all;
        unsigned long seed = 12345u;

        for (int i = 0; i < 100; ++i) {
            seed = (seed * 1103515245u + 12345u) & 0x7fffffffu;
            HuffmanNode* node = leaf('z', static_cast<long long>(seed % 17));
            all.push_back(node);
            heap.push(node);
        }

        bool ordered = true;
        long long previous = -1;
        while (!heap.empty()) {
            const long long f = heap.pop().node->freq;
            if (f < previous) {
                ordered = false;
            }
            previous = f;
        }
        check(ordered, "100 pseudo-random frequencies pop non-decreasing");

        for (HuffmanNode* node : all) {
            delete node;
        }
    }

    // 4. Popping an empty heap is safe.
    {
        MinHeap heap;
        check(heap.empty() && heap.pop().node == nullptr,
              "popping an empty heap returns a null node");
    }

    std::printf("\n%s\n", failures == 0 ? "all heap checks passed"
                                        : "HEAP CHECKS FAILED");
    return failures == 0 ? 0 : 1;
}
