#pragma once

#include <cstddef>
#include <vector>

// One slot per possible byte value. A character is already a number 0..255,
// so it works as an index with no conversion and O(1) read/write.
constexpr int kCharCount = 256;

// Fills freq with zeroes, then counts every byte in data once. O(m).
void countFrequencies(const std::vector<unsigned char>& data,
                      long long freq[kCharCount]);

// How many slots hold a non-zero count. This is k, the heap size in Phase 2.
int countDistinct(const long long freq[kCharCount]);
