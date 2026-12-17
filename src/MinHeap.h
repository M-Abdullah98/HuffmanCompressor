#pragma once

#include <vector>

#include "HuffmanTree.h"

// One entry in the heap: the node, plus the sequence number it was created
// with. Two nodes can share a frequency, so the sequence number is the only
// thing that makes the order total.
struct HeapItem {
    HuffmanNode* node;
    int order;
};

// Array-based binary min-heap of Huffman nodes.
//
// The array is the heap: slot i has children 2i+1 and 2i+2 and parent (i-1)/2.
// Nothing is sorted; only the heap property is maintained, which is why both
// insert and extract-min cost O(log k) and the whole tree build stays O(k log k).
class MinHeap {
public:
    int size() const;
    bool empty() const;

    // Takes ownership of nothing: the pointers belong to the caller.
    // push() stamps the creation order itself, so a caller cannot forget it
    // and get a tree that changes between runs.
    void push(HuffmanNode* node);

    // Smallest node by frequency, ties broken by creation order.
    // Returns {nullptr, 0} when the heap is empty.
    HeapItem pop();

    const HeapItem& top() const;

private:
    // The whole design decision: frequency first, creation order second.
    static bool less(const HeapItem& a, const HeapItem& b);

    void heapifyUp(int index);
    void heapifyDown(int index);

    std::vector<HeapItem> items_;
    int nextOrder_ = 0;
};
