// Phase 8 and 10 verification: a file survives compress then decompress
// unchanged, every sample included, and the timing on a one-megabyte file.
//
// Run with:  ctest --test-dir build --output-on-failure
// or execute build/huffman-decompress-test.exe directly.

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

#include "Compressor.h"

#ifndef HUFF_SAMPLES_DIR
#define HUFF_SAMPLES_DIR "samples"
#endif

namespace {

int failures = 0;

void check(bool ok, const char* what) {
    std::printf("%s  %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) {
        ++failures;
    }
}

std::vector<unsigned char> readFileBytes(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    return std::vector<unsigned char>((std::istreambuf_iterator<char>(in)),
                                     std::istreambuf_iterator<char>());
}

void writeFileBytes(const std::string& path, const std::string& data) {
    std::ofstream out(path, std::ios::binary);
    out.write(data.data(), static_cast<std::streamsize>(data.size()));
}

std::string sample(const char* name) {
    return std::string(HUFF_SAMPLES_DIR) + "/" + name;
}

long long millisSince(const std::chrono::steady_clock::time_point& start) {
    const auto now = std::chrono::steady_clock::now();
    return std::chrono::duration_cast<std::chrono::milliseconds>(now - start).count();
}

// compress -> decompress -> compare with the file we started from.
void roundTrip(const std::string& input, const std::string& tag) {
    const std::string huf = tag + ".huf";
    const std::string back = tag + "_back.txt";

    const CompressResult packed = compressFile(input, huf);
    check(packed.ok, (std::string("compress ") + tag + " succeeds").c_str());
    if (!packed.ok) {
        std::printf("      error said: %s\n", packed.error.c_str());
        return;
    }

    const DecompressResult unpacked = decompressFile(huf, back);
    check(unpacked.ok, (std::string("decompress ") + tag + " succeeds").c_str());
    if (!unpacked.ok) {
        std::printf("      error said: %s\n", unpacked.error.c_str());
        return;
    }

    check(unpacked.writtenBytes == packed.originalBytes,
          (std::string(tag) + ": byte count matches the original").c_str());

    const std::vector<unsigned char> before = readFileBytes(input);
    const std::vector<unsigned char> after = readFileBytes(back);
    check(before == after, (std::string(tag) + ": the bytes match exactly").c_str());
}

// Phase 10, row 6: a file around one megabyte, timed, so the number in the
// report is a measurement and not a guess.
void oneMegabyte(const std::string& passage) {
    constexpr std::size_t kTarget = 1024 * 1024;

    if (passage.empty()) {
        check(false, "samples/story.txt is readable");
        return;
    }

    std::string big;
    big.reserve(kTarget);
    while (big.size() < kTarget) {
        const std::size_t room = kTarget - big.size();
        big.append(passage, 0, std::min(room, passage.size()));
    }
    writeFileBytes("one_meg.txt", big);

    const auto beforeCompress = std::chrono::steady_clock::now();
    const CompressResult packed = compressFile("one_meg.txt", "one_meg.huf");
    const long long compressMs = millisSince(beforeCompress);

    check(packed.ok, "a one-megabyte file compresses");
    if (!packed.ok) {
        std::printf("      error said: %s\n", packed.error.c_str());
        return;
    }
    check(packed.originalBytes == static_cast<long long>(kTarget),
          "it is read as 1,048,576 bytes");

    const auto beforeDecompress = std::chrono::steady_clock::now();
    const DecompressResult back = decompressFile("one_meg.huf", "one_meg_back.txt");
    const long long decompressMs = millisSince(beforeDecompress);

    check(back.ok, "and decompresses");
    if (!back.ok) {
        std::printf("      error said: %s\n", back.error.c_str());
        return;
    }

    const std::vector<unsigned char> original = readFileBytes("one_meg.txt");
    const std::vector<unsigned char> restored = readFileBytes("one_meg_back.txt");
    check(original.size() == kTarget, "the generated file is exactly one mebibyte");
    check(original == restored, "1 MiB round trip: the bytes match exactly");

    // Text with this distribution saved about 31% on the small sample; on a
    // megabyte the 228-byte header is noise, so more than 30% must come back.
    check(packed.percentSaved() > 30.0,
          "1 MiB: more than 30% smaller, so the header is negligible at this size");

    // A loose ceiling, not a speed target: it catches an accidental O(n^2)
    // before the window ever feels it.
    check(compressMs < 5000 && decompressMs < 5000,
          "1 MiB: compress and decompress each finish in under five seconds");

    std::printf(
        "      1 MiB: %lld -> %lld bytes (%.1f%% saved), %lld-byte header, "
        "compress %lld ms, decompress %lld ms\n",
        packed.originalBytes, packed.totalBytes, packed.percentSaved(),
        packed.headerBytes, compressMs, decompressMs);
}

}  // namespace

int main() {
    // 1. The file the report uses: abracadabra, 11 bytes.
    {
        roundTrip(sample("tiny.txt"), "roundtrip_tiny");

        const DecompressResult result =
            decompressFile("roundtrip_tiny.huf", "roundtrip_tiny_again.txt");
        check(result.ok, "tiny.txt decompresses a second time");
        check(result.headerBytes == 38, "its header is read back as 38 bytes");
        check(result.payloadBytes == 3, "its payload is read back as 3 bytes");
        check(result.writtenBytes == 11, "and it produces 11 bytes");
        check(result.distinctCount == 5, "with five distinct characters");
    }

    // 2. An empty file: 13 bytes in, 0 bytes out.
    {
        roundTrip(sample("empty.txt"), "roundtrip_empty");
    }

    // 3. One repeated character, where the root is also a leaf. This is the
    //    case that would loop forever if the decoder insisted on reading bits
    //    to reach a leaf.
    {
        writeFileBytes("roundtrip_single.txt", std::string(7, 'a'));
        roundTrip("roundtrip_single.txt", "roundtrip_single");

        const DecompressResult result =
            decompressFile("roundtrip_single.huf", "roundtrip_single_2.txt");
        check(result.ok && result.distinctCount == 1,
              "a single-character file reports one distinct character");
    }

    // 4. A longer file with all sorts of bytes, so the tree is wider and the
    //    last byte is genuinely padded.
    {
        std::string mixed;
        for (int i = 0; i < 300; ++i) {
            mixed.push_back(static_cast<char>('A' + (i * 7) % 26));
        }
        mixed += "\n\t  \r\n end";
        writeFileBytes("roundtrip_mixed.txt", mixed);
        roundTrip("roundtrip_mixed.txt", "roundtrip_mixed");
    }

    // 4b. Every sample, whatever its shape. One list, one loop: adding a sample
    //     to samples/ and a line here is the whole job.
    struct Sample {
        const char* name;
        const char* tag;
    };

    const Sample samples[] = {
        {"story.txt", "roundtrip_story"},     {"csv.txt", "roundtrip_csv"},
        {"source.txt", "roundtrip_source"},   {"urdu.txt", "roundtrip_urdu"},
        {"repeat.txt", "roundtrip_repeat"},   {"allbytes.bin", "roundtrip_allbytes"},
        {"random.bin", "roundtrip_random"},
    };

    for (const Sample& entry : samples) {
        roundTrip(sample(entry.name), entry.tag);
    }

    // 4c. Phase 10, row 6: one megabyte, with the real timings.
    {
        const std::vector<unsigned char> passage = readFileBytes(sample("story.txt"));
        oneMegabyte(std::string(passage.begin(), passage.end()));
    }

    // 5. A file that is not a .huf file at all.
    {
        writeFileBytes("not_huf.huf", std::string("hello, I am not compressed"));

        const DecompressResult result = decompressFile("not_huf.huf", "not_huf.txt");
        check(!result.ok, "a file without the HUF magic is rejected");
        check(result.error == "This is not a .huf file.",
              "the message says it is not a .huf file");
    }

    // 6. A .huf file that was cut short: the bits run out mid-character.
    {
        const CompressResult packed = compressFile(sample("tiny.txt"), "cut.huf");
        check(packed.ok, "prepared a file to truncate");

        const std::vector<unsigned char> full = readFileBytes("cut.huf");
        const std::string bytes(full.begin(), full.end());
        writeFileBytes("cut.huf", bytes.substr(0, 38));   // keep only the header

        const DecompressResult result = decompressFile("cut.huf", "cut.txt");
        check(!result.ok, "a .huf file with no payload is rejected");
        check(!result.error.empty(), "and it says what went wrong");
    }

    // 7. A missing input.
    {
        const DecompressResult result = decompressFile("no_such_file.huf", "out.txt");
        check(!result.ok, "a missing .huf file fails instead of crashing");
        check(!result.error.empty(), "with a sentence explaining it");
    }

    // One cleanup list, built from the same names the loops used.
    std::vector<std::string> scratch = {
        "roundtrip_tiny.huf",   "roundtrip_tiny_back.txt",  "roundtrip_tiny_again.txt",
        "roundtrip_empty.huf",  "roundtrip_empty_back.txt", "roundtrip_single.huf",
        "roundtrip_single.txt", "roundtrip_single_back.txt", "roundtrip_single_2.txt",
        "roundtrip_mixed.huf",  "roundtrip_mixed.txt",      "roundtrip_mixed_back.txt",
        "one_meg.txt",          "one_meg.huf",              "one_meg_back.txt",
        "not_huf.huf",          "not_huf.txt",              "cut.huf",
        "cut.txt",
    };

    for (const Sample& entry : samples) {
        scratch.push_back(std::string(entry.tag) + ".huf");
        scratch.push_back(std::string(entry.tag) + "_back.txt");
    }

    for (const std::string& path : scratch) {
        std::remove(path.c_str());
    }

    std::printf("\n%s\n", failures == 0 ? "all decompress checks passed"
                                        : "DECOMPRESS CHECKS FAILED");
    return failures == 0 ? 0 : 1;
}
