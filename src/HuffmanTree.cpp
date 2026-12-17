#include "HuffmanTree.h"

#include <string>

#include "MinHeap.h"

HuffmanNode* buildTree(const long long freq[kCharCount]) {
    MinHeap heap;

    // One leaf per character that appears. Character order here is what makes
    // the creation order — and therefore the tie-break — reproducible.
    for (int c = 0; c < kCharCount; ++c) {
        if (freq[c] > 0) {
            heap.push(new HuffmanNode(static_cast<unsigned char>(c), freq[c]));
        }
    }

    if (heap.empty()) {
        return nullptr;
    }

    // Greedy loop: join the two least frequent nodes under a new parent until
    // one node is left. That node is the root, and its frequency is the total
    // number of characters in the file.
    while (heap.size() > 1) {
        HuffmanNode* left = heap.pop().node;
        HuffmanNode* right = heap.pop().node;

        heap.push(new HuffmanNode('\0', left->freq + right->freq, left, right));
    }

    return heap.pop().node;
}

int countNodes(const HuffmanNode* root) {
    if (root == nullptr) {
        return 0;
    }
    return 1 + countNodes(root->left) + countNodes(root->right);
}

int treeDepth(const HuffmanNode* root) {
    if (root == nullptr) {
        return 0;
    }

    const int leftDepth = treeDepth(root->left);
    const int rightDepth = treeDepth(root->right);
    const int deepestChild = leftDepth > rightDepth ? leftDepth : rightDepth;

    // A leaf has no children, and neither subtree adds an edge.
    const bool hasChildren = root->left != nullptr || root->right != nullptr;
    return hasChildren ? deepestChild + 1 : 0;
}

namespace {

// Depth-first walk. Every step down the left branch appends a 0, the right a 1,
// and the path is saved when the walk reaches a leaf. Nothing is stored per
// node: the path string is the only state, which is why the cost is O(k).
void fillCodes(const HuffmanNode* node, const std::string& path,
               std::string codeTable[kCharCount]) {
    if (node == nullptr) {
        return;
    }
    if (node->isLeaf()) {
        codeTable[node->charValue] = path;
        return;
    }

    fillCodes(node->left, path + "0", codeTable);
    fillCodes(node->right, path + "1", codeTable);
}

}  // namespace

void generateCodes(const HuffmanNode* root, std::string codeTable[kCharCount]) {
    for (int c = 0; c < kCharCount; ++c) {
        codeTable[c].clear();
    }

    if (root == nullptr) {
        return;
    }

    if (root->isLeaf()) {
        // One distinct character: its path is empty, and an empty code would
        // never consume a bit, so the decoder would never finish.
        codeTable[root->charValue] = "0";
        return;
    }

    fillCodes(root, "", codeTable);
}

void freeTree(HuffmanNode* root) {
    if (root == nullptr) {
        return;
    }

    // Post-order: free both subtrees before the node that points at them.
    freeTree(root->left);
    freeTree(root->right);
    delete root;
}
