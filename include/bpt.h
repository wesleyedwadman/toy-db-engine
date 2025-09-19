#pragma once
#include <string>
#include <vector>
#include <memory>
#include <optional>
#include "heap.h"

class BPlusTree {
public:
    explicit BPlusTree(size_t order = 32);  // max keys per node (tunable)

    void insert(const std::string& key, const RID& rid);
    // Return all RIDs for an exact match
    std::vector<RID> find(const std::string& key) const;

private:
    struct Node {
        bool leaf{true};
        std::vector<std::string> keys;
        // for leaves
        std::vector<std::vector<RID>> vals;
        // for internals
        std::vector<std::unique_ptr<Node>> child;
        // sibling link for range scans (optional)
        Node* next{nullptr};
    };

    size_t order_;
    std::unique_ptr<Node> root_;

    void splitChild(Node* parent, size_t idx);
    void insertNonFull(Node* n, const std::string& key, const RID& rid);
    std::vector<RID> findIn(Node* n, const std::string& key) const;
};