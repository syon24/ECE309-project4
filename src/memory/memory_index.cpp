// src/memory/memory_index.cpp — YOU IMPLEMENT. Spec §4.3.

#include "memory/memory_index.h"

MemoryIndex::~MemoryIndex() {
    // TODO: free every node (post-order: both children before the node).
    clear();
}

bool MemoryIndex::insert(MemoryRecord rec) {
    // TODO: walk down from root_ (smaller ids left, larger right). Equal id:
    // return false and change nothing. Otherwise attach a new Node where the
    // walk fell off the tree, ++count_, return true.
    // Clue: memory ids arrive as 1, 2, 3, ..., so the tree is one long right
    // spine. A loop handles 5,000 nodes easily; so does recursion.
    Node** lockingtogether = &root_;
    while (*lockingtogether) {
        if (rec.id == (*lockingtogether)->rec.id) return false;
        lockingtogether = rec.id < (*lockingtogether)->rec.id ? &(*lockingtogether)->left :  &(*lockingtogether)->right;
    }
   
    *lockingtogether = new Node{std::move(rec)};
    count_++;
    return true;
}

const MemoryRecord* MemoryIndex::find(std::uint64_t id) const {
    // TODO
     const Node* nod = root_;
    while (nod) {
        if (id == nod->rec.id) return &nod->rec;
        nod = id < nod->rec.id ? nod->left : nod->right;
    }
    return nullptr;
}

bool MemoryIndex::remove(std::uint64_t id) {
    // TODO: leaf, one child, two children (use the in-order successor or
    // predecessor). Spec Appendix C draws all three.
    // Clue: the successor (leftmost node of the right subtree) has no left
    // child but MAY have a right child: that child takes its place.
    // Clue: --count_ exactly once per successful remove. Counting inside
    // the helper AND here double-counts the two-children case.
    // Clue: when the removed node is the root, root_ itself must change.
    Node** lockingtogether = &root_;
    while (*lockingtogether && (*lockingtogether)->rec.id != id)
        lockingtogether = id < (*lockingtogether)->rec.id ? &(*lockingtogether)->left : &(*lockingtogether)->right;
    if (!*lockingtogether) return false;

    Node* n = *lockingtogether;
    if (n->left == nullptr) {
        *lockingtogether = n->right;
    } else if (n->right == nullptr) {
        *lockingtogether = n->left;
    } else {
        Node** success_lk_link = &n->right;
        while ((*success_lk_link)->left) success_lk_link = &(*success_lk_link)->left;
        Node* success_lk = *success_lk_link;

        n->rec = std::move(success_lk->rec);
        *success_lk_link = success_lk->right;
        n = success_lk;
    }
    delete n;
    count_--;
    return true;
}

std::size_t MemoryIndex::size() const noexcept { return count_; }

std::size_t MemoryIndex::height() const {
    // TODO: empty tree = 0, one node = 1, otherwise 1 + the taller child.
    std::size_t hieght = 0;
    std::vector<const Node*> level;
    if (root_) level.push_back(root_);
    while (!level.empty()) {
        hieght++;
        std::vector<const Node*> next;
        for (const Node* n :  level) {
            if (n->left) next.push_back(n->left);
            if (n->right) next.push_back(n->right);
        }
        level.swap(next);
    }
    return hieght;
}

void MemoryIndex::for_each_in_order(const std::function<void(const MemoryRecord&)>& fn) const {
    // TODO: left subtree, then fn(node->rec), then right subtree.
      std::vector<const Node*> stack;
    const Node* n = root_;
    while (n || !stack.empty()) {
        while (n) {
            stack.push_back(n);
            n = n->left;
        }
        n = stack.back();
       
        stack.pop_back();
        fn(n->rec);
        n = n->right;
    }
}

void MemoryIndex::clear() {
    // TODO
    // Clue: after freeing the nodes, set root_ = nullptr and count_ = 0, or
    // the destructor frees them a second time.
    std::vector<Node*> stack;
    if (root_) stack.push_back(root_);
    while (!stack.empty()) {
        Node* n =  stack.back();
        stack.pop_back();
        if (n->left) stack.push_back(n->left);
        if (n->right)   stack.push_back(n->right);
        delete n;
    }
    root_ = nullptr;
    count_ = 0;
}
