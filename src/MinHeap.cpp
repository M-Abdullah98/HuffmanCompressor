#include "MinHeap.h"

#include <utility>

bool MinHeap::less(const HeapItem& a, const HeapItem& b) {
    if (a.node->freq != b.node->freq) {
        return a.node->freq < b.node->freq;
    }
    // Equal frequencies: the node created earlier wins. Without this, the
    // same file could produce a different tree on a different run, and the
    // code table in the report would stop matching the demo.
    return a.order < b.order;
}

int MinHeap::size() const {
    return static_cast<int>(items_.size());
}

bool MinHeap::empty() const {
    return items_.empty();
}

void MinHeap::push(HuffmanNode* node) {
    items_.push_back({node, nextOrder_++});
    heapifyUp(static_cast<int>(items_.size()) - 1);
}

HeapItem MinHeap::pop() {
    if (items_.empty()) {
        return {nullptr, 0};
    }

    HeapItem smallest = items_.front();
    items_.front() = items_.back();
    items_.pop_back();

    if (!items_.empty()) {
        heapifyDown(0);
    }

    return smallest;
}

const HeapItem& MinHeap::top() const {
    return items_.front();
}

void MinHeap::heapifyUp(int index) {
    while (index > 0) {
        const int parent = (index - 1) / 2;
        if (!less(items_[index], items_[parent])) {
            break;
        }
        std::swap(items_[index], items_[parent]);
        index = parent;
    }
}

void MinHeap::heapifyDown(int index) {
    const int count = static_cast<int>(items_.size());

    for (;;) {
        int smallest = index;
        const int left = 2 * index + 1;
        const int right = 2 * index + 2;

        if (left < count && less(items_[left], items_[smallest])) {
            smallest = left;
        }
        if (right < count && less(items_[right], items_[smallest])) {
            smallest = right;
        }
        if (smallest == index) {
            break;
        }

        std::swap(items_[index], items_[smallest]);
        index = smallest;
    }
}
