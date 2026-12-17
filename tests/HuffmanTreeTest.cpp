// Phase 3 verification: the tree that the merge loop builds.
//
// Run with:  ctest --test-dir build --output-on-failure
// or execute build/huffman-tree-test.exe directly.

#include <cstdio>
#include <vector>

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

void clearFreq(long long freq[kCharCount]) {
    for (int i = 0; i < kCharCount; ++i) {
        freq[i] = 0;
    }
}

// Depth of the leaf holding `target`, or -1 when there is no such leaf.
// Depth equals the length of the character's code, so this checks the shape of
// the tree before Phase 4 turns depths into code strings.
int depthOf(const HuffmanNode* node, unsigned char target, int depth = 0) {
    if (node == nullptr) {
        return -1;
    }
    if (node->isLeaf()) {
        return node->charValue == target ? depth : -1;
    }

    const int left = depthOf(node->left, target, depth + 1);
    return left >= 0 ? left : depthOf(node->right, target, depth + 1);
}

}  // namespace

int main() {
    // 1. The proposal's example: a:5 b:2 c:1 d:1.
    {
        long long freq[kCharCount];
        clearFreq(freq);
        freq['a'] = 5;
        freq['b'] = 2;
        freq['c'] = 1;
        freq['d'] = 1;

        HuffmanNode* root = buildTree(freq);

        check(root != nullptr && root->freq == 9, "a:5 b:2 c:1 d:1 gives a root of 9");
        check(countNodes(root) == 7, "four distinct characters give 2k-1 = 7 nodes");
        check(treeDepth(root) == 3, "tree depth is 3 edges");

        // Code lengths from the plan: 1, 2, 3, 3.
        check(depthOf(root, 'a') == 1, "a sits at depth 1 (1-bit code)");
        check(depthOf(root, 'b') == 2, "b sits at depth 2 (2-bit code)");
        check(depthOf(root, 'c') == 3, "c sits at depth 3 (3-bit code)");
        check(depthOf(root, 'd') == 3, "d sits at depth 3 (3-bit code)");

        freeTree(root);
    }

    // 2. abracadabra: a:5 b:2 r:2 c:1 d:1, 11 characters.
    {
        long long freq[kCharCount];
        clearFreq(freq);
        freq['a'] = 5;
        freq['b'] = 2;
        freq['r'] = 2;
        freq['c'] = 1;
        freq['d'] = 1;

        HuffmanNode* root = buildTree(freq);

        check(root != nullptr && root->freq == 11, "root frequency is the file length, 11");
        check(countNodes(root) == 9, "five distinct characters give 9 nodes");
        check(treeDepth(root) == 3, "tree depth is 3 edges");

        // Section 5 of the plan: a=0, c=100, d=101, b=110, r=111.
        check(depthOf(root, 'a') == 1, "a sits at depth 1");
        check(depthOf(root, 'b') == 3, "b sits at depth 3");
        check(depthOf(root, 'r') == 3, "r sits at depth 3");
        check(depthOf(root, 'c') == 3, "c sits at depth 3");
        check(depthOf(root, 'd') == 3, "d sits at depth 3");

        freeTree(root);
    }

    // 3. One distinct character: the root is itself a leaf.
    {
        long long freq[kCharCount];
        clearFreq(freq);
        freq['a'] = 7;

        HuffmanNode* root = buildTree(freq);

        check(root != nullptr && root->isLeaf(), "a single character gives a leaf root");
        check(root != nullptr && root->freq == 7, "the leaf carries the whole file, 7");
        check(treeDepth(root) == 0, "a leaf-only tree has depth 0");
        check(countNodes(root) == 1, "a leaf-only tree has one node");

        freeTree(root);
    }

    // 4. No characters at all.
    {
        long long freq[kCharCount];
        clearFreq(freq);

        HuffmanNode* root = buildTree(freq);

        check(root == nullptr, "an all-zero table builds no tree");
        freeTree(root);   // must be safe with nullptr
    }

    std::printf("\n%s\n", failures == 0 ? "all tree checks passed"
                                        : "TREE CHECKS FAILED");
    return failures == 0 ? 0 : 1;
}
