#pragma once

#include <string>

#include "Frequency.h"   // kCharCount

// A node of the Huffman tree.
//
// Leaves carry a real character and a frequency. Inner nodes carry '\0' and a
// frequency equal to the sum of their two children, because only leaves stand
// for characters that exist in the file.
struct HuffmanNode {
    unsigned char charValue;
    long long freq;
    HuffmanNode* left;
    HuffmanNode* right;

    HuffmanNode(unsigned char c, long long f,
                HuffmanNode* l = nullptr, HuffmanNode* r = nullptr)
        : charValue(c), freq(f), left(l), right(r) {}

    bool isLeaf() const { return left == nullptr && right == nullptr; }
};

// Builds the Huffman tree for a frequency table.
//
// Leaves are created in ascending character order and pushed into the min-heap,
// so equal frequencies are merged oldest-first and the same input always
// produces the same tree. Returns nullptr when no slot holds a count.
//
// The caller owns the result and must release it with freeTree().
HuffmanNode* buildTree(const long long freq[kCharCount]);

// Nodes in the tree (leaves + inner). A tree for k distinct characters has 2k-1.
int countNodes(const HuffmanNode* root);

// Height in edges: a single leaf has depth 0, a root with children has 1 or more.
int treeDepth(const HuffmanNode* root);

// Fills codeTable with each character's bit string: codeTable[c] holds "0"/"1"
// digits, or "" when the character does not appear in the file.
//
// A file with one distinct character has a leaf for a root, whose path would be
// the empty string, so that single character is given the one-bit code "0"
// here rather than in every caller. An empty code would make the decoder loop.
void generateCodes(const HuffmanNode* root, std::string codeTable[kCharCount]);

// Frees every node of the tree. Safe to call with nullptr.
void freeTree(HuffmanNode* root);
