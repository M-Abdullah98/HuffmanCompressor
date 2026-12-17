#pragma once

#include <QString>

// A byte as two uppercase hex digits, which is how every table on screen shows
// a character that cannot be typed.
inline QString hexByte(int c) {
    return QString::number(c, 16).toUpper().rightJustified(2, '0');
}

// Printable characters as themselves, the rest by name, so no cell in a table
// is ever blank or an invisible control character.
inline QString describeChar(int c) {
    if (c == ' ') return "(space)";
    if (c == '\n') return "\\n";
    if (c == '\t') return "\\t";
    if (c == '\r') return "\\r";
    if (c >= 33 && c <= 126) return QString(QChar(c));

    return "0x" + hexByte(c);
}
