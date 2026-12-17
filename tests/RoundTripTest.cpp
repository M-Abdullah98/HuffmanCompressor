// Randomised round trip: many sizes, many byte patterns, every one of them
// compressed and decompressed and compared byte for byte.
//
// The generator is seeded with a constant, so a failure here is reproducible:
// run it twice and the same case fails with the same bytes.
//
// Run with:  ctest --test-dir build --output-on-failure
// or execute build/huffman-roundtrip-test.exe directly.

#include <cstdio>
#include <fstream>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

#include "Compressor.h"
#include "Frequency.h"
#include "HuffmanHeader.h"

namespace {

int failures = 0;
int cases = 0;
long long bytesIn = 0;
long long bytesOut = 0;
int casesPerPattern[5] = {0, 0, 0, 0, 0};

const char* const kPatternNames[5] = {
    "uniform 0-255", "skewed a/b/c", "english-ish letters", "one constant byte",
    "cycling 0-255"};

void fail(int index, std::size_t size, int pattern, const std::string& why) {
    std::printf("FAIL  case %d: %zu bytes, %s: %s\n", index, size,
                kPatternNames[pattern], why.c_str());
    ++failures;
}

std::vector<unsigned char> makeBytes(std::mt19937& rng, std::size_t size, int pattern) {
    std::vector<unsigned char> data;
    data.reserve(size);

    switch (pattern) {
        case 0: {   // every byte value equally likely: no redundancy at all
            std::uniform_int_distribution<int> byte(0, 255);
            for (std::size_t i = 0; i < size; ++i) {
                data.push_back(static_cast<unsigned char>(byte(rng)));
            }
            break;
        }
        case 1: {   // three symbols, badly skewed: lots of redundancy
            std::uniform_int_distribution<int> pick(0, 99);
            for (std::size_t i = 0; i < size; ++i) {
                const int r = pick(rng);
                data.push_back(static_cast<unsigned char>(r < 80 ? 'a' : (r < 95 ? 'b' : 'c')));
            }
            break;
        }
        case 2: {   // letters and spaces: the shape of a real text file
            static const char alphabet[] = "etaoinshrdlu ETA.\n";
            std::uniform_int_distribution<int> pick(0, static_cast<int>(sizeof(alphabet)) - 2);
            for (std::size_t i = 0; i < size; ++i) {
                data.push_back(static_cast<unsigned char>(alphabet[pick(rng)]));
            }
            break;
        }
        case 3: {   // one byte only: the root-is-a-leaf tree
            const auto value = static_cast<unsigned char>(rng() % 256);
            data.assign(size, value);
            break;
        }
        default: {  // every value in order, repeating: k = 256 for any decent size
            for (std::size_t i = 0; i < size; ++i) {
                data.push_back(static_cast<unsigned char>(i % 256));
            }
            break;
        }
    }

    return data;
}

void writeFile(const std::string& path, const std::vector<unsigned char>& data) {
    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char*>(data.data()),
              static_cast<std::streamsize>(data.size()));
}

std::vector<unsigned char> readFile(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    return std::vector<unsigned char>((std::istreambuf_iterator<char>(in)),
                                     std::istreambuf_iterator<char>());
}

// One case: generate, compress, decompress, compare, and check the numbers the
// size report would show agree with the file that was written.
void runOne(std::mt19937& rng, std::size_t size, int pattern) {
    const int index = cases;
    ++cases;
    ++casesPerPattern[pattern];

    const std::vector<unsigned char> original = makeBytes(rng, size, pattern);
    writeFile("rt_in.bin", original);

    const CompressResult packed = compressFile("rt_in.bin", "rt_out.huf");
    if (!packed.ok) {
        fail(index, size, pattern, "compress failed: " + packed.error);
        return;
    }

    const DecompressResult back = decompressFile("rt_out.huf", "rt_back.bin");
    if (!back.ok) {
        fail(index, size, pattern, "decompress failed: " + back.error);
        return;
    }

    const std::vector<unsigned char> restored = readFile("rt_back.bin");
    if (restored != original) {
        fail(index, size, pattern,
             "bytes differ: " + std::to_string(restored.size()) + " back, " +
                 std::to_string(original.size()) + " expected");
        return;
    }

    // The report must describe the file that was actually written.
    const bool headerMatches =
        packed.headerBytes == kFixedHeaderSize + kPairSize * packed.distinctCount;
    if (!headerMatches) {
        fail(index, size, pattern, "header size does not match 13 + 5k");
        return;
    }

    if (packed.totalBytes != packed.headerBytes + packed.payloadBytes) {
        fail(index, size, pattern, "total is not header + payload");
        return;
    }

    if (packed.payloadBytes != (packed.payloadBits + 7) / 8) {
        fail(index, size, pattern, "payload bytes do not match the bit count");
        return;
    }

    // The bit count must be the sum of the code lengths of the real bytes.
    long long expectedBits = 0;
    for (unsigned char c : original) {
        expectedBits += static_cast<long long>(packed.codes[c].size());
    }
    if (expectedBits != packed.payloadBits) {
        fail(index, size, pattern,
             "payload bits are " + std::to_string(packed.payloadBits) + ", codes sum to " +
                 std::to_string(expectedBits));
        return;
    }

    if (packed.originalBytes != static_cast<long long>(size) ||
        back.writtenBytes != static_cast<long long>(size)) {
        fail(index, size, pattern, "reported byte counts do not match the input size");
        return;
    }

    bytesIn += packed.originalBytes;
    bytesOut += packed.totalBytes;
}

}  // namespace

int main(int argc, char** argv) {
    // Fixed seed by default, so a failure is reproducible. Pass any other number
    // as an argument to explore different data: `huffman-roundtrip-test 4242`.
    const unsigned long seed = argc > 1 ? std::stoul(argv[1]) : 20261117u;
    std::mt19937 rng(seed);
    std::printf("seed %lu\n", seed);

    // Sizes that sit on byte and buffer boundaries, plus the awkward ones either
    // side: 0, 1, single-byte payloads, one full byte, the 64 KB write buffer.
    const std::size_t sizes[] = {0,    1,    2,    3,    7,    8,    9,    15,   16,
                                 17,   31,   32,   33,   63,   64,   65,   100,  127,
                                 128,  129,  255,  256,  257,  511,  512,  513,  1000,
                                 1023, 1024, 1025, 4096, 8191, 8192, 8193, 65535,
                                 65536, 65537};

    for (std::size_t size : sizes) {
        for (int pattern = 0; pattern < 5; ++pattern) {
            runOne(rng, size, pattern);
        }
    }

    // Then sizes nobody chose on purpose, with a pattern picked at random.
    std::uniform_int_distribution<int> sizeDist(0, 60000);
    std::uniform_int_distribution<int> patternDist(0, 4);
    for (int i = 0; i < 25; ++i) {
        runOne(rng, static_cast<std::size_t>(sizeDist(rng)), patternDist(rng));
    }

    std::remove("rt_in.bin");
    std::remove("rt_out.huf");
    std::remove("rt_back.bin");

    std::printf("\n%d cases, %lld bytes in, %lld bytes out\n", cases, bytesIn, bytesOut);
    for (int p = 0; p < 5; ++p) {
        std::printf("  %-20s %3d cases\n", kPatternNames[p], casesPerPattern[p]);
    }

    // A silent run that tested nothing would still say "passed".
    const bool enough = cases >= 200 && casesPerPattern[3] >= 30;
    std::printf("%s  %d cases round-tripped byte for byte\n", enough ? "PASS" : "FAIL",
                cases);
    if (!enough) {
        ++failures;
    }

    std::printf("\n%s\n", failures == 0 ? "all randomised round trips passed"
                                        : "RANDOMISED ROUND TRIPS FAILED");
    return failures == 0 ? 0 : 1;
}
