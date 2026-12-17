#pragma once

#include <cstdint>
#include <iosfwd>
#include <string>

#include "Frequency.h"

// A .huf file is a header followed by packed bits. The header is little-endian
// and laid out exactly like this:
//
//   offset  size      field
//   0       3         "HUF"
//   3       8         original size in bytes
//   11      2         number of distinct characters, k
//   13      5 * k     one (character, frequency) pair per character
//   13+5k   rest      packed bits, padded to fill the last byte
//
// The tree is not stored. The decoder rebuilds it from the pairs with the same
// heap and the same merge loop, which is why the tie-break from Phase 2 has to
// be deterministic: the same counts must give the same tree every time.
//
// The original size has a second job. Encoded bits rarely fill whole bytes, so
// the last byte is padded with zeros, and those zeros would decode as extra
// characters. The stored length says exactly when to stop.

constexpr int kMagicSize = 3;
constexpr int kFixedHeaderSize = 3 + 8 + 2;   // 13
constexpr int kPairSize = 5;                  // 1-byte character + 4-byte count

struct HuffHeader {
    std::uint64_t originalSize = 0;
    std::uint16_t distinctCount = 0;
    long long freq[kCharCount] = {};
};

// 13 + 5k for this table. For abracadabra (k = 5) that is 38.
int headerSize(const long long freq[kCharCount]);

// Writes the header at the current position. Returns false if the stream fails.
// A count above 4294967295 would not fit the 4-byte field; that needs a file of
// more than 4 GB of one character, which this project does not handle.
bool writeHeader(std::ostream& out, const long long freq[kCharCount],
                 std::uint64_t originalSize);

// Reads a header back. On failure returns false and puts one readable sentence
// in error, the same way the window reports every other failure.
bool readHeader(std::istream& in, HuffHeader& header, std::string& error);
