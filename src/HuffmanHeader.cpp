#include "HuffmanHeader.h"

#include <cstdint>
#include <istream>
#include <ostream>

namespace {

const char kMagic[kMagicSize] = {'H', 'U', 'F'};

// Written byte by byte instead of dumping the integer, so the file layout does
// not depend on the machine's byte order or the size of unsigned int.
void putLittleEndian(std::ostream& out, std::uint64_t value, int byteCount) {
    for (int i = 0; i < byteCount; ++i) {
        out.put(static_cast<char>(value & 0xFF));
        value >>= 8;
    }
}

bool getLittleEndian(std::istream& in, std::uint64_t& value, int byteCount) {
    value = 0;
    for (int i = 0; i < byteCount; ++i) {
        const int byte = in.get();
        if (byte == EOF) {
            return false;
        }
        value |= static_cast<std::uint64_t>(static_cast<unsigned char>(byte))
                 << (8 * i);
    }
    return true;
}

const char* const kTruncated = "The file ends inside the header.";

}  // namespace

int headerSize(const long long freq[kCharCount]) {
    return kFixedHeaderSize + kPairSize * countDistinct(freq);
}

bool writeHeader(std::ostream& out, const long long freq[kCharCount],
                 std::uint64_t originalSize) {
    // Each count has four bytes in the header. A larger one would be cut down
    // silently on the way out and decoded as a different file, so the write is
    // refused before a single byte is written.
    for (int c = 0; c < kCharCount; ++c) {
        if (freq[c] > static_cast<long long>(UINT32_MAX)) {
            return false;
        }
    }

    out.write(kMagic, kMagicSize);
    putLittleEndian(out, originalSize, 8);
    putLittleEndian(out, static_cast<std::uint64_t>(countDistinct(freq)), 2);

    // Ascending character order, so the same table always writes the same bytes
    // and two runs can be compared with a plain diff.
    for (int c = 0; c < kCharCount; ++c) {
        if (freq[c] == 0) {
            continue;
        }
        out.put(static_cast<char>(static_cast<unsigned char>(c)));
        putLittleEndian(out, static_cast<std::uint64_t>(freq[c]), 4);
    }

    return static_cast<bool>(out);
}

bool readHeader(std::istream& in, HuffHeader& header, std::string& error) {
    header = HuffHeader{};

    char magic[kMagicSize] = {};
    if (!in.read(magic, kMagicSize)) {
        error = kTruncated;
        return false;
    }
    if (magic[0] != 'H' || magic[1] != 'U' || magic[2] != 'F') {
        error = "This is not a .huf file.";
        return false;
    }

    std::uint64_t value = 0;
    if (!getLittleEndian(in, value, 8)) {
        error = kTruncated;
        return false;
    }
    header.originalSize = value;

    if (!getLittleEndian(in, value, 2)) {
        error = kTruncated;
        return false;
    }
    if (value > static_cast<std::uint64_t>(kCharCount)) {
        error = "The header claims more characters than the alphabet holds.";
        return false;
    }
    header.distinctCount = static_cast<std::uint16_t>(value);

    long long total = 0;
    for (int i = 0; i < header.distinctCount; ++i) {
        const int ch = in.get();
        if (ch == EOF) {
            error = kTruncated;
            return false;
        }

        std::uint64_t count = 0;
        if (!getLittleEndian(in, count, 4)) {
            error = kTruncated;
            return false;
        }

        const unsigned char c = static_cast<unsigned char>(ch);
        if (count == 0) {
            error = "The header lists a character with a zero count.";
            return false;
        }
        if (header.freq[c] != 0) {
            error = "The header lists the same character twice.";
            return false;
        }

        header.freq[c] = static_cast<long long>(count);
        total += static_cast<long long>(count);
    }

    // The counts are the only description of the original file the archive
    // carries. If they do not add up to the stored original size, the header is
    // contradicting itself: decoding would produce the wrong number of bytes.
    if (total < 0 || static_cast<std::uint64_t>(total) != header.originalSize) {
        error = "The header's character counts do not add up to its original size.";
        return false;
    }

    return true;
}
