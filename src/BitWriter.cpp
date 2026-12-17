#include "BitWriter.h"

#include <ostream>

BitWriter::BitWriter(std::ostream& out) : out_(out) {}

void BitWriter::writeBit(int bit) {
    // Shift the buffer left and put the new bit in the free low position, so
    // the first bit written ends up at the top of the byte.
    buffer_ = static_cast<unsigned char>((buffer_ << 1) | (bit & 1));
    ++bits_;

    if (bits_ == 8) {
        flush();
    }
}

void BitWriter::writeBits(const std::string& bits) {
    for (char c : bits) {
        writeBit(c == '1' ? 1 : 0);
    }
}

void BitWriter::flush() {
    if (bits_ == 0) {
        return;
    }

    // Pad on the right: the bits already in the buffer are the top `bits_`
    // positions of the byte, the rest are zeros.
    buffer_ = static_cast<unsigned char>(buffer_ << (8 - bits_));
    out_.put(static_cast<char>(buffer_));

    buffer_ = 0;
    bits_ = 0;
}

int BitWriter::pendingBits() const {
    return bits_;
}

bool BitWriter::ok() const {
    return static_cast<bool>(out_);
}
