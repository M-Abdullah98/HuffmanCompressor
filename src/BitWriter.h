#pragma once

#include <iosfwd>
#include <string>

// Packs bits into bytes, most significant bit first.
//
// Codes are not multiples of eight bits long, so the bits have to be joined
// before they can be stored. writeBit pushes one bit into a one-byte buffer;
// the buffer is written out the moment it holds eight. A code like a = 0 or
// c = 100 that ends mid-byte is carried over to the next byte, and whatever is
// left at the end is padded with zeros by flush().
//
// The padding is why the header stores the original size: those trailing zeros
// would otherwise decode as extra characters.
class BitWriter {
public:
    explicit BitWriter(std::ostream& out);

    void writeBit(int bit);

    // Convenience for a code string: '1' writes a one, anything else a zero.
    void writeBits(const std::string& bits);

    // Pads and writes the last partial byte. Writes nothing if the buffer is
    // already empty, so calling it twice is harmless.
    void flush();

    // Bits sitting in the buffer that have not reached a file yet, 0..7.
    int pendingBits() const;

    bool ok() const;

private:
    std::ostream& out_;
    unsigned char buffer_ = 0;
    int bits_ = 0;
};
