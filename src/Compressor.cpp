#include "Compressor.h"

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "BitReader.h"

#include "BitWriter.h"
#include "FileUtils.h"
#include "Frequency.h"
#include "HuffmanHeader.h"
#include "HuffmanTree.h"

namespace {

constexpr std::size_t kWriteBufferBytes = 64 * 1024;

// Writes what has been decoded so far and empties the buffer. One write per
// character would be correct but slow on a large file.
bool flushBuffer(std::ofstream& out, std::string& buffer) {
    if (buffer.empty()) {
        return static_cast<bool>(out);
    }
    out.write(buffer.data(), static_cast<std::streamsize>(buffer.size()));
    buffer.clear();
    return static_cast<bool>(out);
}

}  // namespace

long long CompressResult::savedBytes() const {
    return originalBytes - totalBytes;
}

double CompressResult::percentSaved() const {
    if (originalBytes == 0) {
        return 0.0;
    }
    return 100.0 * static_cast<double>(savedBytes()) /
           static_cast<double>(originalBytes);
}

CompressResult compressFile(const std::string& inputPath,
                            const std::string& outputPath) {
    CompressResult result;
    result.inputPath = inputPath;
    result.outputPath = outputPath;

    std::vector<unsigned char> data;
    if (!readAllBytes(inputPath, data)) {
        result.error = "That file could not be opened.";
        return result;
    }

    long long freq[kCharCount];
    countFrequencies(data, freq);

    result.originalBytes = static_cast<long long>(data.size());
    result.distinctCount = countDistinct(freq);
    result.headerBytes = headerSize(freq);

    for (int c = 0; c < kCharCount; ++c) {
        result.freq[c] = freq[c];
    }

    std::ofstream out(outputPath, std::ios::binary);
    if (!out) {
        result.error = "The .huf file could not be created.";
        return result;
    }

    if (!writeHeader(out, freq, static_cast<std::uint64_t>(data.size()))) {
        result.error = "The header could not be written.";
        return result;
    }

    // An empty file has no characters, so no tree and no bits: the 13-byte
    // header is the whole output.
    if (!data.empty()) {
        HuffmanNode* root = buildTree(freq);
        std::string codes[kCharCount];
        generateCodes(root, codes);

        for (int c = 0; c < kCharCount; ++c) {
            result.codes[c] = codes[c];
        }

        {
            BitWriter writer(out);
            long long bits = 0;

            for (unsigned char c : data) {
                const std::string& code = codes[c];
                writer.writeBits(code);
                bits += static_cast<long long>(code.size());
            }

            writer.flush();
            result.payloadBits = bits;

            if (!writer.ok()) {
                freeTree(root);
                result.error = "The packed bits could not be written.";
                return result;
            }
        }

        freeTree(root);
    }

    out.close();
    if (!out) {
        result.error = "The .huf file could not be saved.";
        return result;
    }

    result.payloadBytes = (result.payloadBits + 7) / 8;
    result.totalBytes = result.headerBytes + result.payloadBytes;
    result.ok = true;
    return result;
}

DecompressResult decompressFile(const std::string& inputPath,
                                const std::string& outputPath) {
    DecompressResult result;
    result.inputPath = inputPath;
    result.outputPath = outputPath;

    std::error_code ec;
    if (!std::filesystem::is_regular_file(inputPath, ec)) {
        result.error = "That .huf file could not be opened.";
        return result;
    }

    std::ifstream in(inputPath, std::ios::binary);
    if (!in) {
        result.error = "That .huf file could not be opened.";
        return result;
    }

    in.seekg(0, std::ios::end);
    const std::streamoff told = in.tellg();
    if (told < 0) {
        result.error = "That .huf file could not be measured.";
        return result;
    }
    const long long fileSize = static_cast<long long>(told);
    in.seekg(0, std::ios::beg);

    HuffHeader header;
    if (!readHeader(in, header, result.error)) {
        return result;
    }

    result.headerBytes = headerSize(header.freq);
    result.distinctCount = header.distinctCount;
    result.payloadBytes = fileSize - result.headerBytes;

    if (result.payloadBytes < 0) {
        result.error = "The header is larger than the file.";
        return result;
    }

    // A file compressed from an empty input: the header is the whole thing, and
    // any payload at all means the archive is not the file the header describes.
    if (header.originalSize == 0) {
        if (result.payloadBytes != 0) {
            result.error = "The header says the file was empty, but bytes follow it.";
            return result;
        }

        const std::string tempPath = outputPath + ".tmp";
        {
            std::ofstream out(tempPath, std::ios::binary);
            if (!out) {
                result.error = "The output file could not be created.";
                return result;
            }
        }
        if (!replaceFile(tempPath, outputPath)) {
            result.error = "The output file could not be saved.";
            return result;
        }
        result.ok = true;
        return result;
    }

    // Every character needs at least one bit, so a header that claims more
    // characters than the payload can hold is damaged. Without this check a
    // corrupted size field would keep this loop writing for a very long time.
    if (static_cast<std::uint64_t>(result.payloadBytes) <
        (header.originalSize + 7) / 8) {
        result.error = "The header and the packed data do not agree.";
        return result;
    }

    HuffmanNode* root = buildTree(header.freq);
    if (root == nullptr) {
        result.error = "The header lists no characters, so there is nothing to decode.";
        return result;
    }

    // Everything is validated and the tree is built before the output is
    // touched. The bytes go to one temporary file that only becomes the real
    // output after the whole decode succeeds, so a damaged archive leaves no
    // truncated file behind for the user to mistake for a restored one.
    const std::string tempPath = outputPath + ".tmp";
    std::ofstream out(tempPath, std::ios::binary);
    if (!out) {
        freeTree(root);
        result.error = "The output file could not be created.";
        return result;
    }

    auto discardTemp = [&tempPath] { std::remove(tempPath.c_str()); };

    std::string buffer;
    buffer.reserve(kWriteBufferBytes);
    bool bitsOk = true;
    bool writeOk = true;
    bool unexpectedBit = false;   // a set bit where a single-leaf file needs 0

    BitReader reader(in);

    // A tree that is a single leaf needs no bit to reach a character, so the loop
    // below writes every byte without asking the reader for anything. The writer
    // still put one 0 bit per character into the payload, though: a lone symbol
    // gets the code "0". Those bits are read here, which is what stops a
    // truncated single-character archive from decoding to its full claimed size.
    if (root->isLeaf()) {
        for (std::uint64_t i = 0; i < header.originalSize; ++i) {
            int bit = 1;
            if (!reader.readBit(bit)) {
                bitsOk = false;
                break;
            }
            if (bit != 0) {
                unexpectedBit = true;
                bitsOk = false;
                break;
            }
        }
    }

    HuffmanNode* current = root;

    for (std::uint64_t produced = 0; bitsOk && produced < header.originalSize;
         ++produced) {
        while (!current->isLeaf()) {
            int bit = 0;
            if (!reader.readBit(bit)) {
                bitsOk = false;
                break;
            }
            current = (bit == 0) ? current->left : current->right;
        }
        if (!bitsOk) {
            break;
        }

        buffer.push_back(static_cast<char>(current->charValue));
        current = root;   // every character starts again at the top of the tree

        if (buffer.size() >= kWriteBufferBytes) {
            writeOk = flushBuffer(out, buffer);
            if (!writeOk) {
                break;
            }
        }
    }

    if (writeOk && bitsOk) {
        writeOk = flushBuffer(out, buffer);
    }

    if (!bitsOk) {
        out.close();
        discardTemp();
        freeTree(root);
        result.error = unexpectedBit
                           ? "The packed data is not the run of zero bits this header describes."
                           : "The file ends before all of its characters were decoded.";
        return result;
    }
    if (!writeOk) {
        out.close();
        discardTemp();
        freeTree(root);
        result.error = "The output file could not be written.";
        return result;
    }

    // The decoder stops at the stored character count, so whatever follows has
    // to be zero padding and nothing else. A file with bytes glued on the end,
    // or with a padding bit set, is rejected instead of being accepted as good.
    if (!reader.endsCleanly()) {
        out.close();
        discardTemp();
        freeTree(root);
        result.error = "The packed data does not end where the header says.";
        return result;
    }

    freeTree(root);

    out.close();
    if (!out) {
        discardTemp();
        result.error = "The output file could not be saved.";
        return result;
    }

    if (!replaceFile(tempPath, outputPath)) {
        result.error = "The output file could not be saved.";
        return result;
    }

    result.writtenBytes = static_cast<long long>(header.originalSize);
    result.ok = true;
    return result;
}
