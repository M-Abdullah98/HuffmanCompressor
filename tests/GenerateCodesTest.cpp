// Phase 4 verification: the codes that the DFS walk produces.
//
// Run with:  ctest --test-dir build --output-on-failure
// or execute build/huffman-codes-test.exe directly.

#include <cstdio>
#include <string>

#include "Frequency.h"
#include "HuffmanTree.h"

namespace {

int failures = 0;

void check(bool ok, const char* what) {
    std::printf("%s  %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) {
        ++failures;
    }
}

void checkCode(const std::string codeTable[kCharCount], char c, const char* expected) {
    const std::string got = codeTable[static_cast<unsigned char>(c)];
    const std::string want(expected);
    const bool ok = got == want;

    std::printf("%s  code for '%c' is \"%s\"%s\n",
                ok ? "PASS" : "FAIL", c, got.c_str(),
                ok ? "" : (" (expected \"" + want + "\")").c_str());
    if (!ok) {
        ++failures;
    }
}

void clearFreq(long long freq[kCharCount]) {
    for (int i = 0; i < kCharCount; ++i) {
        freq[i] = 0;
    }
}

// No code may be the start of another, otherwise decoding is ambiguous.
bool prefixFree(const long long freq[kCharCount],
                const std::string codeTable[kCharCount]) {
    for (int a = 0; a < kCharCount; ++a) {
        if (freq[a] == 0) {
            continue;
        }
        for (int b = 0; b < kCharCount; ++b) {
            if (a == b || freq[b] == 0) {
                continue;
            }
            const std::string& shorter = codeTable[a];
            const std::string& longer = codeTable[b];
            if (longer.compare(0, shorter.size(), shorter) == 0) {
                return false;
            }
        }
    }
    return true;
}

}  // namespace

int main() {
    // 1. The walkthrough from section 5 of the plan, exactly.
    {
        long long freq[kCharCount];
        clearFreq(freq);
        freq['a'] = 5;
        freq['b'] = 2;
        freq['r'] = 2;
        freq['c'] = 1;
        freq['d'] = 1;

        HuffmanNode* root = buildTree(freq);
        std::string codes[kCharCount];
        generateCodes(root, codes);

        checkCode(codes, 'a', "0");
        checkCode(codes, 'c', "100");
        checkCode(codes, 'd', "101");
        checkCode(codes, 'b', "110");
        checkCode(codes, 'r', "111");

        check(codes['q'].empty(), "a character not in the file has no code");
        check(prefixFree(freq, codes), "no code is the start of another");

        // 5*1 + 2*3 + 2*3 + 1*3 + 1*3 = 23 bits, the payload from the walkthrough.
        int bits = 0;
        const char letters[] = {'a', 'b', 'r', 'c', 'd'};
        for (char c : letters) {
            bits += static_cast<int>(freq[static_cast<unsigned char>(c)]) *
                    static_cast<int>(codes[static_cast<unsigned char>(c)].size());
        }
        check(bits == 23, "abracadabra encodes to 23 bits");

        freeTree(root);
    }

    // 2. The proposal's example: a:5 b:2 c:1 d:1.
    {
        long long freq[kCharCount];
        clearFreq(freq);
        freq['a'] = 5;
        freq['b'] = 2;
        freq['c'] = 1;
        freq['d'] = 1;

        HuffmanNode* root = buildTree(freq);
        std::string codes[kCharCount];
        generateCodes(root, codes);

        // In the last merge the four-count node pops before a(5), so it becomes
        // the left child and the most common character gets the one-bit code 1.
        checkCode(codes, 'a', "1");
        checkCode(codes, 'b', "00");
        checkCode(codes, 'c', "010");
        checkCode(codes, 'd', "011");
        check(prefixFree(freq, codes), "the four-code table is prefix-free");

        freeTree(root);
    }

    // 3. One distinct character: never the empty string.
    {
        long long freq[kCharCount];
        clearFreq(freq);
        freq['a'] = 7;

        HuffmanNode* root = buildTree(freq);
        std::string codes[kCharCount];
        generateCodes(root, codes);

        checkCode(codes, 'a', "0");
        check(codes['a'].size() == 1, "a single character is still one bit, not zero");

        freeTree(root);
    }

    // 4. An empty file, and a table that was not cleared by the caller.
    {
        long long freq[kCharCount];
        clearFreq(freq);

        std::string codes[kCharCount];
        codes['x'] = "stale";

        generateCodes(buildTree(freq), codes);   // nullptr root
        check(codes['x'].empty(), "an empty tree clears the table and adds nothing");
    }

    std::printf("\n%s\n", failures == 0 ? "all code checks passed"
                                        : "CODE CHECKS FAILED");
    return failures == 0 ? 0 : 1;
}
