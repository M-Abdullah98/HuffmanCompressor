// Phase 7 verification: a whole file goes through count, tree, codes, header
// and bits, and the numbers come back for the window.
//
// Run with:  ctest --test-dir build --output-on-failure
// or execute build/huffman-compress-test.exe directly.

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

std::string sample(const char* name) {
    return std::string(HUFF_SAMPLES_DIR) + "/" + name;
}

}  // namespace

int main() {
    // 1. samples/tiny.txt, the file the report uses everywhere.
    {
        const std::string output = "compress_tiny.huf";
        const CompressResult result = compressFile(sample("tiny.txt"), output);

        check(result.ok, "tiny.txt compresses without error");
        if (!result.ok) {
            std::printf("      error said: %s\n", result.error.c_str());
        }

        check(result.originalBytes == 11, "the original is 11 bytes");
        check(result.distinctCount == 5, "five distinct characters");
        check(result.headerBytes == 38, "the header is 38 bytes (13 + 5x5)");
        check(result.payloadBits == 23, "23 bits are packed before padding");
        check(result.payloadBytes == 3, "the payload is 3 bytes");
        check(result.totalBytes == 41, "the whole file is 41 bytes");
        check(result.savedBytes() == -30, "it grew by 30 bytes, and says so");
        check(result.percentSaved() < 0.0, "the saved percentage is negative");

        const std::vector<unsigned char> bytes = readFileBytes(output);
        check(bytes.size() == 41, "the .huf file on disk is 41 bytes");
        check(bytes.size() == result.totalBytes, "the file matches the reported total");

        check(bytes.size() > 13 && bytes[0] == 'H' && bytes[1] == 'U' && bytes[2] == 'F',
              "the file starts with HUF");
        check(bytes.size() > 3 && bytes[3] == 11, "offset 3 holds the original size, 11");
        check(bytes.size() > 11 && bytes[11] == 5, "offset 11 holds k = 5");

        // The payload starts right after the 38-byte header.
        check(bytes.size() == 41 && bytes[38] == 0x6E && bytes[39] == 0x8A &&
              bytes[40] == 0xDC,
              "the payload after the header is 6E 8A DC");
    }

    // 2. An empty file: header only, still a valid .huf.
    {
        const std::string output = "compress_empty.huf";
        const CompressResult result = compressFile(sample("empty.txt"), output);

        check(result.ok, "an empty file still compresses");
        check(result.originalBytes == 0, "the original is 0 bytes");
        check(result.distinctCount == 0, "no distinct characters");
        check(result.headerBytes == 13, "the header is only the 13 fixed bytes");
        check(result.payloadBytes == 0, "there are no packed bits");
        check(result.totalBytes == 13, "so the .huf file is 13 bytes");

        const std::vector<unsigned char> bytes = readFileBytes(output);
        check(bytes.size() == 13, "the empty .huf file on disk is 13 bytes");
    }

    // 3. Compressing twice must give byte-identical files. This is the tie-break
    //    from Phase 2 showing up in the output.
    {
        const CompressResult first = compressFile(sample("tiny.txt"), "compress_a.huf");
        const CompressResult second = compressFile(sample("tiny.txt"), "compress_b.huf");

        check(first.ok && second.ok, "both runs succeed");
        check(readFileBytes("compress_a.huf") == readFileBytes("compress_b.huf"),
              "two runs produce byte-identical .huf files");
    }

    // 4. A file that is not there.
    {
        const CompressResult result = compressFile(sample("no_such_file.txt"),
                                                   "compress_missing.huf");

        check(!result.ok, "a missing input fails instead of crashing");
        check(!result.error.empty(), "and explains why in a sentence");
        check(result.error == "That file could not be opened.",
              "the message says the file could not be opened");
    }

    std::remove("compress_tiny.huf");
    std::remove("compress_empty.huf");
    std::remove("compress_a.huf");
    std::remove("compress_b.huf");

    std::printf("\n%s\n", failures == 0 ? "all compress checks passed"
                                        : "COMPRESS CHECKS FAILED");
    return failures == 0 ? 0 : 1;
}
