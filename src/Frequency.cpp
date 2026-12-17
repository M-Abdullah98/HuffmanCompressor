#include "Frequency.h"

// The whole point of the array: no search, no hashing, one increment per byte.
void countFrequencies(const std::vector<unsigned char>& data,
                      long long freq[kCharCount]) {
    for (int i = 0; i < kCharCount; ++i) {
        freq[i] = 0;
    }

    for (std::size_t i = 0; i < data.size(); ++i) {
        // data[i] is unsigned char, so the index is always 0..255.
        // With a plain char it would go negative above 127 and read
        // memory outside the array.
        freq[data[i]]++;
    }
}

int countDistinct(const long long freq[kCharCount]) {
    int distinct = 0;

    for (int i = 0; i < kCharCount; ++i) {
        if (freq[i] > 0) {
            ++distinct;
        }
    }

    return distinct;
}
