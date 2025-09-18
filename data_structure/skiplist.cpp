#include <iostream>
#include <cstdlib>
#include <ctime>
#include <vector>
#include <memory>
#include <limits>

const float P = 0.5;   // Probability for level up
const int MAX_LEVEL = 16;

struct Node {
    std::string key;
    std::string value;
    std::vector<Node*> forward;

    Node(const std::string& k, const std::string& v, int level)
        : key(k), value(v), forward(level + 1, nullptr) {}
};

class SkipList {
public:
    SkipList() : level(0) {
        // Create head with dummy key, max level
        head = new Node("", "", MAX_LEVEL);
        std::srand(std::time(nullptr));
    }

    ~SkipList() {
        Node* current = head;
        while (current) {
            Node* next = current->forward[0];
            delete current;
            current = next;
        }
    }

    // Insert key-value
    void insert(const std::string& key, const std::string& value) {
        std::vector<Node*> update(MAX_LEVEL + 1, nullptr);
        Node* current = head;

        // Step 1: Find insert position
        for (int i = level; i >= 0; i--) {
            while (current->forward[i] && current->forward[i]->key < key) {
                current = current->forward[i];
            }
            update[i] = current;
        }

        current = current->forward[0];

        // Step 2: If key exists, update value
        if (current && current->key == key) { 
            current->value = value;
            return;
        }

        // Step 3: Insert new node
        int newLevel = randomLevel();
        if (newLevel > level) {
            for (int i = level + 1; i <= newLevel; i++) {
                update[i] = head;
            }
            level = newLevel;
        }

        Node* newNode = new Node(key, value, newLevel);

        for (int i = 0; i <= newLevel; i++) {
            newNode->forward[i] = update[i]->forward[i];
            update[i]->forward[i] = newNode;
        }
    }

    // Find by key
    std::string find(const std::string& key) const {
        Node* current = head;

        for (int i = level; i >= 0; i--) {
            while (current->forward[i] && current->forward[i]->key < key) {
                current = current->forward[i];
            }
        }

        current = current->forward[0];

        if (current && current->key == key) {
            return current->value;
        }
        return ""; // Not found
    }

    // Erase key
    void erase(const std::string& key) {
        std::vector<Node*> update(MAX_LEVEL + 1, nullptr);
        Node* current = head;

        for (int i = level; i >= 0; i--) {
            while (current->forward[i] && current->forward[i]->key < key) {
                current = current->forward[i];
            }
            update[i] = current;
        }

        current = current->forward[0];

        if (current && current->key == key) {
            for (int i = 0; i <= level; i++) {
                if (update[i]->forward[i] != current) break;
                update[i]->forward[i] = current->forward[i];
            }
            delete current;

            while (level > 0 && head->forward[level] == nullptr) {
                level--;
            }
        }
    }

    // Debug print
    void display() const {
        for (int i = 0; i <= level; i++) {
            Node* node = head->forward[i];
            std::cout << "Level " << i << ": ";
            while (node) {
                std::cout << "(" << node->key << "," << node->value << ") ";
                node = node->forward[i];
            }
            std::cout << "\n";
        }
    }

private:
    Node* head;
    int level;

    int randomLevel() const {
        int lvl = 0;
        while (((double)std::rand() / RAND_MAX) < P && lvl < MAX_LEVEL) {
            lvl++;
        }
        return lvl;
    }
};
