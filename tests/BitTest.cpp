// Phase 6 verification: bits go into bytes and come back out in the same order.
//
// Run with:  ctest --test-dir build --output-on-failure
// or execute build/huffman-bits-test.exe directly.

#include <cstdio>
#include <sstream>
#include <string>

#include "BitReader.h"
#include "BitWriter.h"
#include "Frequency.h"
#include "HuffmanTree.h"

namespace {

int failures = 0;

void check(bool ok, const char* what) {
    std::printf("%s  %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) {
        ++failures;
    }
}

void clearFreq(long long freq[kCharCount]) {
    for (int i = 0; i < kCharCount; ++i) {
        freq[i] = 0;
    }
}

// Section 5 of the plan: a=0, c=100, d=101, b=110, r=111 for abracadabra.
const char* const kAbracadabraBits = "01101110100010101101110";

std::string packedToBytes(const std::string& bits) {
    std::ostringstream out;
    BitWriter writer(out);
    writer.writeBits(bits);
    writer.flush();
    return out.str();
}

std::string bitsFromBytes(const std::string& bytes, int count) {
    std::istringstream in(bytes);
    BitReader reader(in);
    std::string bits;
    reader.readBits(count, bits);
    return bits;
}

}  // namespace

int main() {
    // 1. The walkthrough: 23 bits become three bytes.
    {
        const std::string bytes = packedToBytes(kAbracadabraBits);

        check(bytes.size() == 3, "23 bits are packed into 3 bytes");
        check(bytes.size() == 3 && static_cast<unsigned char>(bytes[0]) == 0x6E,
              "first byte is 6E");
        check(bytes.size() == 3 && static_cast<unsigned char>(bytes[1]) == 0x8A,
              "second byte is 8A");
        check(bytes.size() == 3 && static_cast<unsigned char>(bytes[2]) == 0xDC,
              "third byte is DC (seven bits plus one zero of padding)");
    }

    // 2. And they come back out in the same order.
    {
        const std::string bytes("\x6E\x8A\xDC", 3);
        const std::string bits = bitsFromBytes(bytes, 23);

        check(bits == kAbracadabraBits, "the 23 bits read back unchanged");
        check(bits.size() == 23, "exactly 23 bits were read, padding ignored");
    }

    // 3. The codes from Phase 4 produce those same bytes, which is what the
    //    compressor will do once Phase 7 exists.
    {
        long long freq[kCharCount];
        clearFreq(freq);
        freq['a'] = 5;
        freq['b'] = 2;
        freq['r'] = 2;
        freq['c'] = 1;
        freq['d'] = 1;

        HuffmanNode* root = buildTree(freq);
        std::string codes[kCharCount];
        generateCodes(root, codes);

        std::ostringstream out;
        {
            BitWriter writer(out);
            const std::string text = "abracadabra";
            for (char c : text) {
                writer.writeBits(codes[static_cast<unsigned char>(c)]);
            }
            writer.flush();
        }

        const std::string bytes = out.str();
        check(bytes.size() == 3, "encoding abracadabra from the tree also gives 3 bytes");
        check(bytes.size() == 3 && static_cast<unsigned char>(bytes[0]) == 0x6E &&
              static_cast<unsigned char>(bytes[1]) == 0x8A &&
              static_cast<unsigned char>(bytes[2]) == 0xDC,
              "the tree's codes give 6E 8A DC");

        freeTree(root);
    }

    // 4. Bit order: the first bit written is the high bit of the byte.
    {
        std::ostringstream out;
        BitWriter writer(out);
        writer.writeBit(1);
        writer.writeBit(0);
        writer.flush();

        const std::string bytes = out.str();
        check(bytes.size() == 1 && static_cast<unsigned char>(bytes[0]) == 0x80,
              "writing 1 then 0 gives 0x80, so bits are most significant first");
    }

    // 4b. The plan's own small example: 10110010 then 1 gives B2 80.
    {
        const std::string bytes = packedToBytes("101100101");
        check(bytes.size() == 2 && static_cast<unsigned char>(bytes[0]) == 0xB2 &&
              static_cast<unsigned char>(bytes[1]) == 0x80,
              "10110010 + 1 gives B2 80");
        check(bitsFromBytes(bytes, 9) == "101100101",
              "those nine bits read back as 101100101");
    }

    // 5. A byte boundary in the middle: 9 bits become 2 bytes.
    {
        const std::string bytes = packedToBytes("111111111");
        check(bytes.size() == 2, "nine bits spill into a second byte");
        check(bytes.size() == 2 && static_cast<unsigned char>(bytes[0]) == 0xFF &&
              static_cast<unsigned char>(bytes[1]) == 0x80,
              "the spill byte is 0x80");
    }

    // 6. Writing nothing writes nothing.
    {
        std::ostringstream out;
        BitWriter writer(out);
        writer.flush();
        writer.flush();
        check(out.str().empty(), "flushing an empty writer writes no byte");
    }

    // 7. Reading past the end reports failure instead of inventing bits.
    {
        const std::string bytes("\x6E", 1);
        std::istringstream in(bytes);
        BitReader reader(in);
        std::string bits;

        check(reader.readBits(8, bits), "eight bits read from one byte");
        check(!reader.readBits(1, bits) && reader.failed(),
              "reading a ninth bit fails instead of returning padding");
        check(reader.bitsRead() == 8, "the counter stops at 8 bits");
    }

    std::printf("\n%s\n", failures == 0 ? "all bit checks passed"
                                        : "BIT CHECKS FAILED");
    return failures == 0 ? 0 : 1;
}
