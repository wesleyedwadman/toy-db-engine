#include "bpt.h"
#include <algorithm>

BPlusTree::BPlusTree(size_t order) : order_(order), root_(std::make_unique<Node>()) {
    root_->leaf = true;
}

static size_t lower_bound_idx(const std::vector<std::string>& a, const std::string& k){
    return std::lower_bound(a.begin(), a.end(), k) - a.begin();
}

void BPlusTree::splitChild(Node* parent, size_t i){
    auto& child = parent->child[i];
    auto newNode = std::make_unique<Node>();
    newNode->leaf = child->leaf;

    size_t mid = child->keys.size()/2;
    std::string midKey = child->keys[mid];

    if (child->leaf) {
        // move upper half to new leaf
        newNode->keys.assign(child->keys.begin()+mid, child->keys.end());
        newNode->vals.assign(child->vals.begin()+mid, child->vals.end());
        child->keys.resize(mid);
        child->vals.resize(mid);
        // link leaves
        newNode->next = child->next;
        child->next = newNode.get();

        // promote first key of new leaf
        parent->keys.insert(parent->keys.begin()+ (long)i, newNode->keys.front());
        parent->child.insert(parent->child.begin()+ (long)i + 1, std::move(newNode));
    } else {
        // internal: mid key goes up; right side to new internal
        newNode->keys.assign(child->keys.begin()+mid+1, child->keys.end());
        newNode->child.assign(std::make_move_iterator(child->child.begin()+mid+1),
                              std::make_move_iterator(child->child.end()));
        child->keys.resize(mid);
        child->child.resize(mid+1);
        parent->keys.insert(parent->keys.begin()+ (long)i, midKey);
        parent->child.insert(parent->child.begin()+ (long)i + 1, std::move(newNode));
    }
}

void BPlusTree::insertNonFull(Node* n, const std::string& key, const RID& rid){
    if (n->leaf) {
        size_t i = lower_bound_idx(n->keys, key);
        if (i < n->keys.size() && n->keys[i] == key) {
            n->vals[i].push_back(rid);
        } else {
            n->keys.insert(n->keys.begin() + (long)i, key);
            n->vals.insert(n->vals.begin() + (long)i, std::vector<RID>{rid});
        }
    } else {
        size_t i = lower_bound_idx(n->keys, key);
        if (i < n->keys.size() && key >= n->keys[i]) ++i;
        // split child if full (leaf fullness measured by keys size)
        Node* c = n->child[i].get();
        if ((c->leaf && c->keys.size() >= order_) ||
            (!c->leaf && c->keys.size() >= order_)) {
            splitChild(n, i);
            if (key >= n->keys[i]) ++i;
        }
        insertNonFull(n->child[i].get(), key, rid);
    }
}

void BPlusTree::insert(const std::string& key, const RID& rid){
    Node* r = root_.get();
    // if root is full, grow height
    if ((r->leaf && r->keys.size() >= order_) ||
        (!r->leaf && r->keys.size() >= order_)) {
        auto newRoot = std::make_unique<Node>();
        newRoot->leaf = false;
        newRoot->child.push_back(std::move(root_));
        root_ = std::move(newRoot);
        splitChild(root_.get(), 0);
    }
    insertNonFull(root_.get(), key, rid);
}

std::vector<RID> BPlusTree::findIn(Node* n, const std::string& key) const {
    if (n->leaf) {
        size_t i = lower_bound_idx(n->keys, key);
        if (i < n->keys.size() && n->keys[i]==key) return n->vals[i];
        return {};
    }
    size_t i = lower_bound_idx(n->keys, key);
    if (i < n->keys.size() && key >= n->keys[i]) ++i;
    return findIn(n->child[i].get(), key);
}

std::vector<RID> BPlusTree::find(const std::string& key) const {
    return findIn(root_.get(), key);
}