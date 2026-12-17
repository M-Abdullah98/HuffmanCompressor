#pragma once

#include <iosfwd>
#include <string>

// Reads bits back out of a byte stream, most significant bit first, which is
// the order BitWriter packed them in.
//
// The reader has no idea where the real data ends: the last byte of a file is
// padded with zeros. The caller stops when it has produced the number of
// characters the header promised, and only then does it stop asking for bits.
class BitReader {
public:
    explicit BitReader(std::istream& in);

    // Takes one bit. Returns false when the stream has run out, and then
    // failed() becomes true: that means the file was cut short, not that the
    // data ended cleanly.
    bool readBit(int& bit);

    bool readBits(int count, std::string& out);

    bool failed() const;

    // Bits handed out so far. Useful when a message has to say how far the
    // decoder got before the file ran out.
    long long bitsRead() const;

    // True when nothing is left but the padding the writer added: the unused
    // bits in the final byte are zeros and the stream is at its end. False means
    // extra bytes or a set padding bit, which is damage rather than a clean end.
    bool endsCleanly();

private:
    std::istream& in_;
    unsigned char buffer_ = 0;
    int bitsLeft_ = 0;   // bits still unused in buffer_
    bool failed_ = false;
    long long bitsRead_ = 0;
};
