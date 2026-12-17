// Phase 1 verification: the archive is treated as untrusted input.
//
// Each block below is one of the seven anomalies from the v2.0 inspection, and
// each one fails loudly instead of writing a wrong file or crashing:
//
//   F-02  single-leaf payload is really read
//   F-03  header counts must add up to the stored original size
//   F-04  a frequency that does not fit four bytes is refused
//   F-05  duplicate symbols, zero counts and contradictory sizes are rejected
//   F-06  trailing bytes and set padding bits are rejected
//   F-07  a failed decode leaves no partial output behind
//
// F-01 (a .huf choosing itself as the output file) lives in the window and is
// checked in tests/GuiSmokeTest.cpp.
//
// Run with:  ctest --test-dir build --output-on-failure

#include <cstdint>
#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

#include "Compressor.h"
#include "FileUtils.h"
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

std::string readText(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)),
                       std::istreambuf_iterator<char>());
}

void writeText(const std::string& path, const std::string& bytes) {
    std::ofstream out(path, std::ios::binary);
    out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
}

bool exists(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    return static_cast<bool>(in);
}

void appendLittleEndian(std::string& bytes, std::uint64_t value, int byteCount) {
    for (int i = 0; i < byteCount; ++i) {
        bytes.push_back(static_cast<char>(value & 0xFF));
        value >>= 8;
    }
}

void clearFreq(long long freq[kCharCount]) {
    for (int i = 0; i < kCharCount; ++i) {
        freq[i] = 0;
    }
}

// A header that readHeader() has to reject, built by hand so the fields can
// contradict each other the way a damaged file would.
std::string handBuiltHeader(std::uint64_t originalSize,
                            const std::vector<std::pair<unsigned char, std::uint32_t>>& pairs) {
    std::string bytes = "HUF";
    appendLittleEndian(bytes, originalSize, 8);
    appendLittleEndian(bytes, pairs.size(), 2);
    for (const auto& pair : pairs) {
        bytes.push_back(static_cast<char>(pair.first));
        appendLittleEndian(bytes, pair.second, 4);
    }
    return bytes;
}

std::string readHeaderError(const std::string& bytes) {
    writeText("validation_header.huf", bytes);

    std::ifstream in("validation_header.huf", std::ios::binary);
    HuffHeader header;
    std::string error;
    const bool ok = readHeader(in, header, error);
    return ok ? std::string() : error;
}

}  // namespace

int main() {
    // ---- F-03: the counts must add up to the original size ------------------
    {
        long long freq[kCharCount];
        clearFreq(freq);
        freq['a'] = 4;

        {
            std::ofstream out("validation_sum.huf", std::ios::binary);
            check(writeHeader(out, freq, 5), "a header can be written with a wrong total");
        }

        std::ifstream in("validation_sum.huf", std::ios::binary);
        HuffHeader header;
        std::string error;
        check(!readHeader(in, header, error),
              "a header whose counts total 4 but claim 5 bytes is rejected");
        check(error == "The header's character counts do not add up to its original size.",
              "and the message says the counts do not add up");

        // Zero size with a character listed is the same contradiction.
        {
            std::ofstream out("validation_sum.huf", std::ios::binary);
            writeHeader(out, freq, 0);
        }
        std::ifstream again("validation_sum.huf", std::ios::binary);
        check(!readHeader(again, header, error),
              "a header claiming 0 bytes with one character is rejected");
    }

    // ---- F-04: a count larger than the four-byte field is refused ----------
    {
        long long freq[kCharCount];
        clearFreq(freq);
        freq['a'] = static_cast<long long>(UINT32_MAX) + 1;

        {
            std::ofstream out("validation_overflow.huf", std::ios::binary);
            check(!writeHeader(out, freq, static_cast<std::uint64_t>(freq['a'])),
                  "a frequency that needs more than 32 bits is refused");
        }
        check(readText("validation_overflow.huf").empty(),
              "and nothing at all is written to the file");
    }

    // ---- F-05: duplicate symbols and zero counts ---------------------------
    {
        const std::string duplicate =
            handBuiltHeader(2, {{'a', 1}, {'a', 1}});
        check(readHeaderError(duplicate) == "The header lists the same character twice.",
              "a header listing the same character twice is rejected");

        const std::string zeroCount = handBuiltHeader(1, {{'a', 0}});
        check(readHeaderError(zeroCount) == "The header lists a character with a zero count.",
              "a header listing a character with a zero count is rejected");
    }

    // ---- F-02: a single-leaf archive really has its payload checked --------
    // 995 copies of one byte: the writer gives the lone symbol the code "0", so
    // the payload is 995 bits, 125 bytes with 5 padding bits.
    {
        writeText("validation_single.txt", std::string(995, 'a'));

        const CompressResult packed =
            compressFile("validation_single.txt", "validation_single.huf");
        check(packed.ok && packed.payloadBytes == 125,
              "a single-character file packs 995 bits into 125 bytes");

        const std::string intact = readText("validation_single.huf");
        check(intact.size() == 143, "the single-character archive is 143 bytes");

        // Cut the payload short: fewer bytes than the character count needs, so
        // the size check rejects it before a single byte is decoded.
        writeText("validation_single_cut.huf", intact.substr(0, intact.size() - 1));
        const DecompressResult cut =
            decompressFile("validation_single_cut.huf", "validation_single_cut.txt");
        check(!cut.ok, "a single-leaf archive with a short payload is rejected");
        check(cut.error == "The header and the packed data do not agree.",
              "and the message says the header and payload disagree");
        check(!exists("validation_single_cut.txt") &&
                  !exists("validation_single_cut.txt.tmp"),
              "the failed decode leaves neither output nor temporary file");

        // The bits a single-leaf file writes are all zeros. The decoder used to
        // ignore them completely and report 995 bytes restored whatever they
        // held, so this is the check F-02 adds.
        std::string badBit = intact;
        badBit[18] = static_cast<char>(badBit[18] | 0x80);   // first payload byte
        writeText("validation_single_bit.huf", badBit);
        const DecompressResult bitSet =
            decompressFile("validation_single_bit.huf", "validation_single_bit.txt");
        check(!bitSet.ok, "a set payload bit in a single-leaf archive is rejected");
        check(bitSet.error ==
                  "The packed data is not the run of zero bits this header describes.",
              "and the message says the payload is not the expected zero bits");
        check(!exists("validation_single_bit.txt"), "no output is written for it");

        // Flip one padding bit in the last byte: the characters still decode,
        // so only a padding check can notice.
        std::string badPadding = intact;
        badPadding.back() = static_cast<char>(badPadding.back() | 1);
        writeText("validation_single_pad.huf", badPadding);
        const DecompressResult padded =
            decompressFile("validation_single_pad.huf", "validation_single_pad.txt");
        check(!padded.ok, "a set padding bit at the end of the payload is rejected");
        check(padded.error == "The packed data does not end where the header says.",
              "and the message says the packed data ends wrong");

        const DecompressResult good =
            decompressFile("validation_single.huf", "validation_single_back.txt");
        check(good.ok && readText("validation_single_back.txt") == std::string(995, 'a'),
              "the intact single-leaf archive still round-trips");
        check(!exists("validation_single_back.txt.tmp"),
              "the temporary file is gone after a successful decode");
    }

    // ---- F-06: bytes glued on the end of a normal archive ------------------
    {
        const CompressResult packed = compressFile("validation_single.txt", "validation_tail.huf");
        check(packed.ok, "prepared a multi-byte file to pad");

        const std::string intact = readText("validation_tail.huf");
        writeText("validation_tail.huf", intact + std::string(2, '\0'));

        const DecompressResult result =
            decompressFile("validation_tail.huf", "validation_tail.txt");
        check(!result.ok, "an archive with two zero bytes glued on is rejected");
        check(result.error == "The packed data does not end where the header says.",
              "and the message says the packed data ends wrong");
        check(!exists("validation_tail.txt"), "no output file is left behind");
    }

    // ---- An empty archive must have no payload at all ----------------------
    {
        long long freq[kCharCount];
        clearFreq(freq);

        std::string bytes;
        {
            std::ofstream out("validation_empty.huf", std::ios::binary);
            writeHeader(out, freq, 0);
        }
        bytes = readText("validation_empty.huf") + std::string(1, '\0');
        writeText("validation_empty.huf", bytes);

        const DecompressResult result =
            decompressFile("validation_empty.huf", "validation_empty.txt");
        check(!result.ok, "an empty archive with payload bytes is rejected");
        check(result.error == "The header says the file was empty, but bytes follow it.",
              "and the message says bytes follow an empty header");
    }

    // ---- F-07: a decode that fails halfway leaves no partial output --------
    {
        const CompressResult packed = compressFile("validation_single.txt", "validation_atomic.huf");
        check(packed.ok, "prepared a file to truncate mid-payload");

        const std::string intact = readText("validation_atomic.huf");
        // Keep the 18-byte header and a sliver of payload, so the decode starts
        // writing bytes and then runs out.
        writeText("validation_atomic.huf", intact.substr(0, 22));

        const DecompressResult result =
            decompressFile("validation_atomic.huf", "validation_atomic.txt");
        check(!result.ok, "a payload cut short mid-file is rejected");
        check(!exists("validation_atomic.txt"),
              "no half-restored file is left under the real name");
        check(!exists("validation_atomic.txt.tmp"),
              "and the temporary file is cleaned up");
    }

    // ---- A good archive still writes exactly once --------------------------
    {
        const CompressResult packed = compressFile("validation_single.txt", "validation_ok.huf");
        const DecompressResult result =
            decompressFile("validation_ok.huf", "validation_ok.txt");
        check(packed.ok && result.ok, "a normal archive decodes");
        check(readText("validation_ok.txt") == readText("validation_single.txt"),
              "and the bytes match the original");

        // Decoding over an existing file replaces it rather than failing.
        writeText("validation_ok.txt", "old contents");
        const DecompressResult again =
            decompressFile("validation_ok.huf", "validation_ok.txt");
        check(again.ok && readText("validation_ok.txt") == readText("validation_single.txt"),
              "decoding over an existing file replaces it");
    }

    const char* const scratch[] = {
        "validation_header.huf",  "validation_sum.huf",      "validation_overflow.huf",
        "validation_single.txt",  "validation_single.huf",   "validation_single_cut.huf",
        "validation_single_cut.txt", "validation_single_bit.huf", "validation_single_bit.txt",
        "validation_single_pad.huf", "validation_single_pad.txt",
        "validation_single_back.txt", "validation_tail.huf", "validation_tail.txt",
        "validation_empty.huf",   "validation_empty.txt",    "validation_atomic.huf",
        "validation_atomic.txt",  "validation_ok.huf",       "validation_ok.txt",
    };

    for (const char* path : scratch) {
        std::remove(path);
    }

    std::printf("\n%s\n", failures == 0 ? "all archive validation checks passed"
                                       : "ARCHIVE VALIDATION CHECKS FAILED");
    return failures == 0 ? 0 : 1;
}
