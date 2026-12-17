// Phase 5 verification: the header is written to a real file and read back.
//
// Run with:  ctest --test-dir build --output-on-failure
// or execute build/huffman-header-test.exe directly.

#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

#include "Frequency.h"
#include "HuffmanHeader.h"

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

void abracadabra(long long freq[kCharCount]) {
    clearFreq(freq);
    freq['a'] = 5;
    freq['b'] = 2;
    freq['r'] = 2;
    freq['c'] = 1;
    freq['d'] = 1;
}

const char* const kTempFile = "header_test.huf";

std::vector<unsigned char> readFileBytes(const char* path) {
    std::ifstream in(path, std::ios::binary);
    return std::vector<unsigned char>((std::istreambuf_iterator<char>(in)),
                                     std::istreambuf_iterator<char>());
}

void writeFileBytes(const char* path, const std::string& bytes) {
    std::ofstream out(path, std::ios::binary);
    out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
}

}  // namespace

int main() {
    // 1. abracadabra: 13 + 5*5 = 38 bytes, written and read back.
    {
        long long freq[kCharCount];
        abracadabra(freq);

        check(headerSize(freq) == 38, "header size for abracadabra is 38 bytes");

        {
            std::ofstream out(kTempFile, std::ios::binary);
            const bool wrote = writeHeader(out, freq, 11);
            check(wrote, "header writes to a file without errors");
        }

        const std::vector<unsigned char> bytes = readFileBytes(kTempFile);
        check(bytes.size() == 38, "the file on disk is exactly 38 bytes");
        check(bytes.size() >= 3 && bytes[0] == 'H' && bytes[1] == 'U' && bytes[2] == 'F',
              "the file starts with the magic bytes HUF");
        check(bytes.size() >= 11 && bytes[3] == 11, "original size 11 is stored little-endian");
        check(bytes.size() >= 13 && bytes[11] == 5 && bytes[12] == 0,
              "distinct count 5 sits at offset 11");
        // Offset 13 is the character, 14..17 its 4-byte count, 18 the next pair.
        check(bytes.size() >= 19 && bytes[13] == 'a' && bytes[14] == 5 &&
              bytes[15] == 0 && bytes[16] == 0 && bytes[17] == 0 && bytes[18] == 'b',
              "the first pair is 'a' with count 5 at offset 13, then 'b' at 18");

        // Now read it back with the real reader.
        std::ifstream in(kTempFile, std::ios::binary);
        HuffHeader header;
        std::string error;
        const bool read = readHeader(in, header, error);

        check(read, "the header reads back");
        check(error.empty(), "no error message on a good header");
        check(header.originalSize == 11, "original size round-trips as 11");
        check(header.distinctCount == 5, "distinct count round-trips as 5");
        check(header.freq['a'] == 5 && header.freq['b'] == 2 && header.freq['r'] == 2 &&
              header.freq['c'] == 1 && header.freq['d'] == 1,
              "every frequency round-trips");
        check(header.freq['x'] == 0, "characters not in the file are zero after reading");
    }

    // 2. Wrong magic: rejected with a message, not a crash.
    {
        writeFileBytes(kTempFile, std::string("XYZ") + std::string(40, '\0'));

        std::ifstream in(kTempFile, std::ios::binary);
        HuffHeader header;
        std::string error;
        const bool read = readHeader(in, header, error);

        check(!read, "a file that does not start with HUF is rejected");
        check(error == "This is not a .huf file.", "the message says it is not a .huf file");
    }

    // 3. A file that stops in the middle of the header.
    {
        writeFileBytes(kTempFile, std::string("HUF") + std::string(4, '\0'));

        std::ifstream in(kTempFile, std::ios::binary);
        HuffHeader header;
        std::string error;
        const bool read = readHeader(in, header, error);

        check(!read, "a truncated header is rejected");
        check(!error.empty(), "a truncated header still produces a message");
    }

    // 4. An empty file: a 13-byte header and nothing else.
    {
        long long freq[kCharCount];
        clearFreq(freq);

        check(headerSize(freq) == 13, "an empty table needs only the 13 fixed bytes");

        {
            std::ofstream out(kTempFile, std::ios::binary);
            writeHeader(out, freq, 0);
        }

        std::ifstream in(kTempFile, std::ios::binary);
        HuffHeader header;
        std::string error;
        const bool read = readHeader(in, header, error);

        check(read && header.originalSize == 0 && header.distinctCount == 0,
              "an empty file round-trips as size 0 with no pairs");
    }

    std::remove(kTempFile);

    std::printf("\n%s\n", failures == 0 ? "all header checks passed"
                                        : "HEADER CHECKS FAILED");
    return failures == 0 ? 0 : 1;
}
