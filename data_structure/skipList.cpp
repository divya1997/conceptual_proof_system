#include <string>
#include <random>
#include <vector>
#include <functional>
#include <limits>
#include <memory>
#include <iostream>
#include <cassert>

//g++ -std=c++17 -O2 -o skiplist_test main.cpp

template<typename Key, typename Compare = std::less<Key>>
class SkipList {
public:
    // public types
    using key_type = Key;
    using size_type = std::size_t;
    using compare_type = Compare;

    // Node
    struct Node {
        key_type key;
        std::vector<Node*> forward; // forward[i] -> next node at level i

        explicit Node(const key_type& k, int level)
            : key(k), forward(level, nullptr) {}
    };

    // Iterator (forward only)
    class Iterator {
    public:
        using value_type = Key;
        using reference = Key&;
        using pointer = Key*;

        Iterator(Node* n = nullptr) : node(n) {}
        const Key& operator*() const { return node->key; }
        const Key* operator->() const { return &node->key; }
        Iterator& operator++() { if (node) node = node->forward[0]; return *this; }
        Iterator operator++(int) { Iterator tmp = *this; ++(*this); return tmp; }
        bool operator==(const Iterator& o) const { return node == o.node; }
        bool operator!=(const Iterator& o) const { return node != o.node; }
    private:
        Node* node;
        friend class SkipList;
    };

    // Constructor
    SkipList(int max_level = 32, double p = 0.5, Compare cmp = Compare())
        : MAX_LEVEL(max_level), P(p), cmp(cmp), level(0), sz(0), rng(std::random_device{}()),
          dist(0.0, 1.0)
    {
        // Create header with key = default-initialized and max_level forward pointers
        header = new Node(key_type(), MAX_LEVEL);
    }

    // Non-copyable (for simplicity); can implement copy if needed
    SkipList(const SkipList&) = delete;
    SkipList& operator=(const SkipList&) = delete;

    // Movable
    SkipList(SkipList&& other) noexcept
        : MAX_LEVEL(other.MAX_LEVEL), P(other.P), cmp(std::move(other.cmp)),
          level(other.level), sz(other.sz), rng(std::random_device{}()), dist(0.0,1.0)
    {
        header = other.header;
        other.header = nullptr;
        other.sz = 0;
        other.level = 0;
    }

    ~SkipList() {
        clear();
        delete header;
        header = nullptr;
    }

    // Insert: returns true if inserted (false if duplicate found)
    bool insert(const key_type& key) {
        std::vector<Node*> update(MAX_LEVEL, nullptr);
        Node* x = header;

        // Find place to insert (record the path)
        for (int i = level; i >= 0; --i) {
            while (x->forward[i] && cmp(x->forward[i]->key, key)) {
                x = x->forward[i];
            }
            update[i] = x;
        }

        x = x->forward[0];
        // If key already present, do not insert (change this if duplicates allowed)
        if (x && !cmp(key, x->key) && !cmp(x->key, key)) {
            return false;
        }

        int rndLevel = random_level();
        if (rndLevel > level) {
            for (int i = level + 1; i <= rndLevel; ++i) update[i] = header;
            level = rndLevel;
        }

        Node* newNode = new Node(key, rndLevel + 1);
        for (int i = 0; i <= rndLevel; ++i) {
            newNode->forward[i] = update[i]->forward[i];
            update[i]->forward[i] = newNode;
        }
        ++sz;
        return true;
    }

    // Erase: returns true if erased, false if not found
    bool erase(const key_type& key) {
        std::vector<Node*> update(MAX_LEVEL, nullptr);
        Node* x = header;
        for (int i = level; i >= 0; --i) {
            while (x->forward[i] && cmp(x->forward[i]->key, key)) {
                x = x->forward[i];
            }
            update[i] = x;
        }

        x = x->forward[0];
        if (!x || cmp(key, x->key) || cmp(x->key, key)) {
            return false; // not found
        }

        for (int i = 0; i <= level; ++i) {
            if (update[i]->forward[i] != x) break;
            update[i]->forward[i] = x->forward[i];
        }

        delete x;
        --sz;

        // adjust level
        while (level > 0 && header->forward[level] == nullptr) {
            --level;
        }

        return true;
    }

    // Find: returns pointer to node or nullptr
    Node* find_node(const key_type& key) const {
        Node* x = header;
        for (int i = level; i >= 0; --i) {
            while (x->forward[i] && cmp(x->forward[i]->key, key)) x = x->forward[i];
        }
        x = x->forward[0];
        if (x && !cmp(key, x->key) && !cmp(x->key, key)) return x;
        return nullptr;
    }

    // contains
    bool contains(const key_type& key) const {
        return find_node(key) != nullptr;
    }

    // size
    size_type size() const noexcept { return sz; }

    // clear all nodes (except header)
    void clear() noexcept {
        Node* curr = header->forward[0];
        while (curr) {
            Node* next = curr->forward[0];
            delete curr;
            curr = next;
        }
        // reset header forwards
        for (int i = 0; i < MAX_LEVEL; ++i) header->forward[i] = nullptr;
        level = 0;
        sz = 0;
    }

    // iterator begin/end
    Iterator begin() const { return Iterator(header->forward[0]); }
    Iterator end() const { return Iterator(nullptr); }

    // debug print (level-wise)
    void print_debug(std::ostream& os = std::cout) const {
        os << "SkipList: size=" << sz << ", level=" << level << "\n";
        for (int i = level; i >= 0; --i) {
            os << "L" << i << ": ";
            Node* node = header->forward[i];
            while (node) {
                os << node->key << " ";
                node = node->forward[i];
            }
            os << "\n";
        }
    }

private:
    const int MAX_LEVEL;
    const double P; // probability for random level
    Compare cmp;
    Node* header;
    int level; // current highest level (0-based)
    size_type sz;

    // random engine
    mutable std::mt19937 rng;
    mutable std::uniform_real_distribution<double> dist;

    // returns level in range [0, MAX_LEVEL-1]
    int random_level() {
        int lvl = 0;
        while (lvl + 1 < MAX_LEVEL && dist(rng) < P) ++lvl;
        return lvl;
    }
};














int main() {
    SkipList<int> s(16, 0.5); // max level 16, p = 0.5

    // Insert
    for (int i = 1; i <= 20; ++i) {
        s.insert(i * 10);
    }

    // Attempt duplicate
    bool inserted = s.insert(100);
    std::cout << "Insert duplicate 100 (should be false): " << std::boolalpha << inserted << "\n";

    // Print
    s.print_debug();

    // Find & contains
    std::cout << "Contains 50? " << s.contains(50) << "\n";
    std::cout << "Contains 55? " << s.contains(55) << "\n";

    // Erase
    s.erase(50);
    std::cout << "After erasing 50:\n";
    s.print_debug();

    // Iterate
    std::cout << "Iterate: ";
    for (auto it = s.begin(); it != s.end(); ++it) {
        std::cout << *it << " ";
    }
    std::cout << "\nSize: " << s.size() << "\n";

    return 0;
}
