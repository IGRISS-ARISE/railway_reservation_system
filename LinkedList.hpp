#ifndef LINKEDLIST_HPP
#define LINKEDLIST_HPP

#include <vector>
#include <utility>
#include <functional>

namespace Railway {

template<typename T>
class LinkedList {
    struct Node {
        T data;
        Node *next;
        explicit Node(const T &d) : data(d), next(nullptr) {}
    };
    
    Node *head;
    int size;

public:
    LinkedList() : head(nullptr), size(0) {}

    // Destructor
    ~LinkedList() { clear(); }

    // Move Constructor
    LinkedList(LinkedList&& other) noexcept : head(other.head), size(other.size) {
        other.head = nullptr;
        other.size = 0;
    }

    // Move Assignment Operator
    LinkedList& operator=(LinkedList&& other) noexcept {
        if (this != &other) {
            clear();
            head = other.head;
            size = other.size;
            other.head = nullptr;
            other.size = 0;
        }
        return *this;
    }

    // Disable Copying
    LinkedList(const LinkedList&) = delete;
    LinkedList& operator=(const LinkedList&) = delete;

    // Clear list
    void clear() {
        while (head) {
            Node *temp = head;
            head = head->next;
            delete temp;
        }
        size = 0;
    }

    // Add element to front
    void add(const T &data) {
        Node *newNode = new Node(data);
        newNode->next = head;
        head = newNode;
        size++;
    }

    // ============================================
    // SEARCH OPERATIONS
    // ============================================

    // Find first matching element (returns pointer to data)
    template<typename Pred>
    T* findIf(Pred pred) {
        Node *current = head;
        while (current) {
            if (pred(current->data)) {
                return &current->data;
            }
            current = current->next;
        }
        return nullptr;
    }

    // Find first matching element (const version)
    template<typename Pred>
    const T* findIf(Pred pred) const {
        Node *current = head;
        while (current) {
            if (pred(current->data)) {
                return &current->data;
            }
            current = current->next;
        }
        return nullptr;
    }

    // ============================================
    // REMOVAL OPERATIONS (FIXED)
    // ============================================

    // Remove FIRST matching element only
    template<typename Pred>
    bool removeFirstIf(Pred pred) {
        Node* current = head;
        Node* prev = nullptr;
        
        while (current) {
            if (pred(current->data)) {
                if (prev) {
                    prev->next = current->next;
                } else {
                    head = current->next;
                }
                delete current;
                size--;
                return true;
            }
            prev = current;
            current = current->next;
        }
        return false;
    }

    // Remove ALL matching elements (FIXED - was broken in original)
    template<typename Pred>
    int removeAllIf(Pred pred) {
        int removedCount = 0;
        Node* current = head;
        Node* prev = nullptr;
        
        while (current) {
            if (pred(current->data)) {
                Node* toDelete = current;
                
                if (prev) {
                    prev->next = current->next;
                    current = current->next;
                } else {
                    head = current->next;
                    current = head;
                }
                
                delete toDelete;
                size--;
                removedCount++;
            } else {
                prev = current;
                current = current->next;
            }
        }
        
        return removedCount;
    }

    // Legacy method - calls removeFirstIf for backward compatibility
    template<typename Pred>
    void removeIf(Pred pred) {
        removeFirstIf(pred);
    }

    // ============================================
    // UPDATE OPERATIONS (NEW)
    // ============================================

    // Update all matching elements
    template<typename Pred, typename UpdateFunc>
    int updateIf(Pred pred, UpdateFunc updateFunc) {
        int updatedCount = 0;
        Node* current = head;
        
        while (current) {
            if (pred(current->data)) {
                updateFunc(current->data);
                updatedCount++;
            }
            current = current->next;
        }
        
        return updatedCount;
    }

    // ============================================
    // UTILITY OPERATIONS
    // ============================================

    // Count matching elements
    template<typename Pred>
    int count(Pred pred) const {
        int cnt = 0;
        Node* current = head;
        
        while (current) {
            if (pred(current->data)) {
                cnt++;
            }
            current = current->next;
        }
        
        return cnt;
    }

    // Get all elements as vector
    std::vector<T> getAll() const {
        std::vector<T> result;
        Node *current = head;
        while (current) {
            result.push_back(current->data);
            current = current->next;
        }
        return result;
    }

    // Check if list contains element matching predicate
    template<typename Pred>
    bool contains(Pred pred) const {
        return findIf(pred) != nullptr;
    }

    // Get size
    int getSize() const { return size; }

    // Check if empty
    bool isEmpty() const { return head == nullptr; }

    // ============================================
    // ITERATOR SUPPORT (NEW)
    // ============================================

    class Iterator {
        Node* current;
    public:
        explicit Iterator(Node* node) : current(node) {}
        
        T& operator*() { return current->data; }
        T* operator->() { return &current->data; }
        
        Iterator& operator++() {
            if (current) current = current->next;
            return *this;
        }
        
        bool operator!=(const Iterator& other) const {
            return current != other.current;
        }
    };

    Iterator begin() { return Iterator(head); }
    Iterator end() { return Iterator(nullptr); }
};

} // namespace Railway

#endif