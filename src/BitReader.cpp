#include "BitReader.h"

#include <cstdio>
#include <istream>

BitReader::BitReader(std::istream& in) : in_(in) {}

bool BitReader::readBit(int& bit) {
    if (bitsLeft_ == 0) {
        const int byte = in_.get();
        if (byte == EOF) {
            failed_ = true;
            return false;
        }
        buffer_ = static_cast<unsigned char>(byte);
        bitsLeft_ = 8;
    }

    // bitsLeft_ counts what is still unused, so the next bit is the highest
    // one not yet taken.
    --bitsLeft_;
    bit = (buffer_ >> bitsLeft_) & 1;
    ++bitsRead_;
    return true;
}

bool BitReader::readBits(int count, std::string& out) {
    out.clear();

    for (int i = 0; i < count; ++i) {
        int bit = 0;
        if (!readBit(bit)) {
            return false;
        }
        out.push_back(bit == 1 ? '1' : '0');
    }

    return true;
}

bool BitReader::failed() const {
    return failed_;
}

long long BitReader::bitsRead() const {
    return bitsRead_;
}

bool BitReader::endsCleanly() {
    if (failed_) {
        return false;
    }

    if (bitsLeft_ > 0) {
        const int mask = (1 << bitsLeft_) - 1;
        if ((buffer_ & mask) != 0) {
            return false;
        }
    }

    return in_.peek() == EOF;
}
