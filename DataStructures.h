#pragma once
// ============================================================================
//  DataStructures.h
//  Our own implementations of the data structures used in the project.
//  (No std::list / std::queue / std::unordered_map are used anywhere.)
//
//   LinkedList<T>  : singly linked list with tail pointer  -> bookings, activity log
//   Queue<T>       : linked queue (FIFO)                   -> waiting lists, BFS
//   HashTable<V>   : separate chaining + rehashing         -> PNR search, airport codes,
//                                                             flight/day inventory
// ============================================================================
#include <cstddef>
#include <string>
#include <vector>

// ---------------------------------------------------------------------------
//  Singly Linked List
//  pushFront O(1) | pushBack O(1) (tail pointer) | traversal O(n) | space O(n)
// ---------------------------------------------------------------------------
template <typename T>
class LinkedList {
public:
    struct Node {
        T data;
        Node* next;
        explicit Node(const T& value) : data(value), next(nullptr) {}
    };

    LinkedList() : head_(nullptr), tail_(nullptr), size_(0) {}
    LinkedList(const LinkedList&) = delete;
    LinkedList& operator=(const LinkedList&) = delete;
    ~LinkedList() { clear(); }

    // Returns a reference to the stored element. Nodes are heap allocated, so the
    // reference/pointer stays valid until the list is cleared.
    T& pushFront(const T& value) {
        Node* n = new Node(value);
        n->next = head_;
        head_ = n;
        if (!tail_) tail_ = n;
        ++size_;
        return n->data;
    }

    T& pushBack(const T& value) {
        Node* n = new Node(value);
        if (tail_) tail_->next = n; else head_ = n;
        tail_ = n;
        ++size_;
        return n->data;
    }

    Node* head() const { return head_; }
    std::size_t size() const { return size_; }
    bool empty() const { return size_ == 0; }

    void clear() {
        while (head_) {
            Node* t = head_;
            head_ = head_->next;
            delete t;
        }
        tail_ = nullptr;
        size_ = 0;
    }

private:
    Node* head_;
    Node* tail_;
    std::size_t size_;
};

// ---------------------------------------------------------------------------
//  Queue (FIFO) built on linked nodes
//  enqueue O(1) | dequeue O(1) | front O(1) | remove/position O(n)
// ---------------------------------------------------------------------------
template <typename T>
class Queue {
    struct Node {
        T data;
        Node* next;
        explicit Node(const T& v) : data(v), next(nullptr) {}
    };

public:
    Queue() : head_(nullptr), tail_(nullptr), size_(0) {}
    Queue(const Queue&) = delete;
    Queue& operator=(const Queue&) = delete;
    ~Queue() { clear(); }

    void enqueue(const T& value) {
        Node* n = new Node(value);
        if (tail_) tail_->next = n; else head_ = n;
        tail_ = n;
        ++size_;
    }

    bool dequeue(T& out) {
        if (!head_) return false;            // exceptional case: empty queue
        Node* t = head_;
        out = t->data;
        head_ = head_->next;
        if (!head_) tail_ = nullptr;
        delete t;
        --size_;
        return true;
    }

    bool front(T& out) const {
        if (!head_) return false;
        out = head_->data;
        return true;
    }

    // Removes the first element equal to value (used when a waiting passenger cancels).
    bool remove(const T& value) {
        Node* prev = nullptr;
        for (Node* cur = head_; cur; prev = cur, cur = cur->next) {
            if (cur->data == value) {
                if (prev) prev->next = cur->next; else head_ = cur->next;
                if (cur == tail_) tail_ = prev;
                delete cur;
                --size_;
                return true;
            }
        }
        return false;
    }

    // 1-based position in the queue, 0 if not found.
    int position(const T& value) const {
        int pos = 1;
        for (Node* cur = head_; cur; cur = cur->next, ++pos)
            if (cur->data == value) return pos;
        return 0;
    }

    std::size_t size() const { return size_; }
    bool empty() const { return size_ == 0; }

    void clear() {
        T dummy;
        while (dequeue(dummy)) {}
    }

private:
    Node* head_;
    Node* tail_;
    std::size_t size_;
};

// ---------------------------------------------------------------------------
//  Hash Table (string key -> V), separate chaining, automatic rehashing
//  find / insert / erase : O(1) average, O(n) worst case | space O(n)
//  Entries are heap nodes, so pointers returned by find()/getOrCreate() stay
//  valid even after the table grows.
// ---------------------------------------------------------------------------
template <typename V>
class HashTable {
    struct Entry {
        std::string key;
        V value;
        Entry* next;
        explicit Entry(const std::string& k) : key(k), value(), next(nullptr) {}
    };

public:
    explicit HashTable(std::size_t initialBuckets = 64)
        : buckets_(initialBuckets < 8 ? 8 : initialBuckets, nullptr), size_(0) {}
    HashTable(const HashTable&) = delete;
    HashTable& operator=(const HashTable&) = delete;
    ~HashTable() { clear(); }

    V* find(const std::string& key) const {
        for (Entry* e = buckets_[indexOf(key)]; e; e = e->next)
            if (e->key == key) return &e->value;
        return nullptr;
    }

    bool contains(const std::string& key) const { return find(key) != nullptr; }

    // Returns the value for key, creating a default-constructed one if missing.
    V& getOrCreate(const std::string& key, bool* created = nullptr) {
        if (V* existing = find(key)) {
            if (created) *created = false;
            return *existing;
        }
        if (size_ + 1 > buckets_.size() * 3 / 4) rehash(buckets_.size() * 2);
        Entry* e = new Entry(key);
        std::size_t i = indexOf(key);
        e->next = buckets_[i];
        buckets_[i] = e;
        ++size_;
        if (created) *created = true;
        return e->value;
    }

    bool erase(const std::string& key) {
        std::size_t i = indexOf(key);
        Entry* prev = nullptr;
        for (Entry* e = buckets_[i]; e; prev = e, e = e->next) {
            if (e->key == key) {
                if (prev) prev->next = e->next; else buckets_[i] = e->next;
                delete e;
                --size_;
                return true;
            }
        }
        return false;
    }

    std::size_t size() const { return size_; }

    template <typename F>
    void forEach(F func) const {
        for (Entry* head : buckets_)
            for (Entry* e = head; e; e = e->next) func(e->key, e->value);
    }

    void clear() {
        for (Entry*& head : buckets_) {
            while (head) {
                Entry* t = head;
                head = head->next;
                delete t;
            }
        }
        size_ = 0;
    }

private:
    // djb2 hash function
    static std::size_t hashKey(const std::string& s) {
        std::size_t h = 5381;
        for (unsigned char c : s) h = ((h << 5) + h) + c;
        return h;
    }
    std::size_t indexOf(const std::string& key) const { return hashKey(key) % buckets_.size(); }

    void rehash(std::size_t newCount) {
        std::vector<Entry*> fresh(newCount, nullptr);
        for (Entry* head : buckets_) {
            while (head) {
                Entry* next = head->next;
                std::size_t i = hashKey(head->key) % newCount;
                head->next = fresh[i];
                fresh[i] = head;
                head = next;
            }
        }
        buckets_.swap(fresh);
    }

    std::vector<Entry*> buckets_;
    std::size_t size_;
};
