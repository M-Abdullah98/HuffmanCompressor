#pragma once

#include <string>
#include <vector>

// Reads a whole file in binary mode.
// Text mode on Windows would turn \r\n into \n and change the byte count,
// which breaks the compress/decompress round trip.
// Returns false if the file cannot be opened.
bool readAllBytes(const std::string& path, std::vector<unsigned char>& out);

// Moves a finished temporary file onto its final name, replacing an old file if
// one is there. The temporary file is removed when the move fails, so a failed
// run never leaves half-written output behind.
bool replaceFile(const std::string& tempPath, const std::string& finalPath);
