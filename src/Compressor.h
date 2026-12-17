#pragma once

#include <string>

#include "Frequency.h"

// Everything the window needs to fill the size report after a compression.
// The compressor does not know a window exists: it returns numbers and the
// MainWindow puts them in labels.
struct CompressResult {
    bool ok = false;

    // One readable sentence when ok is false, empty otherwise.
    std::string error;

    std::string inputPath;
    std::string outputPath;

    long long originalBytes = 0;   // the file before compression
    long long headerBytes = 0;     // 13 + 5k, from HuffmanHeader
    long long payloadBytes = 0;    // packed bits, padded to whole bytes
    long long payloadBits = 0;     // packed bits before padding
    long long totalBytes = 0;      // header + payload
    int distinctCount = 0;         // k

    // The tables the window shows. Copied out of the algorithm rather than
    // recomputed, so the numbers on screen are the numbers that were used.
    long long freq[kCharCount] = {};
    std::string codes[kCharCount];

    // Negative when the file grew, which is normal for small inputs: the
    // header does not shrink with the file.
    long long savedBytes() const;
    double percentSaved() const;
};

// Everything the window needs after a decompression. Simpler than
// CompressResult because the interesting number is just "did we get the
// original back".
struct DecompressResult {
    bool ok = false;
    std::string error;

    std::string inputPath;
    std::string outputPath;

    long long headerBytes = 0;    // 13 + 5k read from the file
    long long payloadBytes = 0;   // the packed bits that followed it
    long long writtenBytes = 0;   // characters written, from the header
    int distinctCount = 0;
};

// Reads inputPath, counts characters, builds the tree, generates the codes,
// writes the header, packs the bits and saves outputPath.
//
// An empty input still produces a valid .huf file: a 13-byte header and no
// payload. A file that cannot be read, or an output that cannot be created,
// comes back with ok == false and a sentence in error.
CompressResult compressFile(const std::string& inputPath,
                            const std::string& outputPath);

// Reads a .huf file, rebuilds the tree from the frequency pairs in the header,
// then walks the bits from the root to a leaf for every character until the
// stored original size is reached.
//
// The header's original size is what stops the walk. Without it the zero
// padding in the last byte would decode as extra characters.
DecompressResult decompressFile(const std::string& inputPath,
                                const std::string& outputPath);
