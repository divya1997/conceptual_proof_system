// custom_vector.hpp

#include <memory>
#include <algorithm>
#include <initializer_list>
#include <stdexcept>
#include <utility>
#include <cstddef>
#include <iostream>
#include <string>
#include <vector>
#include <chrono>
#include <type_traits>
#include <cstring>

//g++ -std=c++17 -O3 -o vector_optimized vector.cpp

template<typename T, typename Alloc = std::allocator<T>>
class Vector {
public:
    // types
    using value_type = T;
    using allocator_type = Alloc;
    using size_type = std::size_t;
    using difference_type = std::ptrdiff_t;
    using reference = value_type&;
    using const_reference = const value_type&;
    using pointer = typename std::allocator_traits<Alloc>::pointer;
    using const_pointer = typename std::allocator_traits<Alloc>::const_pointer;
    using iterator = pointer;
    using const_iterator = const_pointer;

private:
    // Optimization: Check if type is trivially copyable for fast memcpy operations
    static constexpr bool is_trivially_relocatable = 
        std::is_trivially_copyable_v<T> && std::is_trivially_destructible_v<T>;

public:
    // constructors / destructor
    explicit Vector(const Alloc& alloc = Alloc()) noexcept
        : _alloc(alloc), _data(nullptr), _size(0), _capacity(0) {}

    Vector(size_type n, const T& val, const Alloc& alloc = Alloc())
        : _alloc(alloc), _data(nullptr), _size(0), _capacity(0) {
        reserve(n);
        for (size_type i = 0; i < n; ++i) {
            emplace_back(val);
        }
    }

    explicit Vector(size_type n)
        : Vector() {
        reserve(n);
        for (size_type i = 0; i < n; ++i) {
            emplace_back();
        }
    }

    Vector(std::initializer_list<T> init, const Alloc& alloc = Alloc())
        : Vector(alloc) {
        reserve(init.size());
        for (const auto& v : init) emplace_back(v);
    }

    // copy constructor
    Vector(const Vector& other) : Vector(other._alloc) {
        reserve(other._size);
        if constexpr (is_trivially_relocatable) {
            std::memcpy(_data, other._data, other._size * sizeof(T));
            _size = other._size;
        } else {
            for (size_type i = 0; i < other._size; ++i)
                emplace_back(other._data[i]);
        }
    }

    // move constructor
    Vector(Vector&& other) noexcept
        : _alloc(std::move(other._alloc)), _data(other._data), 
          _size(other._size), _capacity(other._capacity) {
        other._data = nullptr; other._size = 0; other._capacity = 0;
    }

    // copy assign
    Vector& operator=(const Vector& other) {
        if (this == &other) return *this;
        clear();
        reserve(other._size);
        if constexpr (is_trivially_relocatable) {
            std::memcpy(_data, other._data, other._size * sizeof(T));
            _size = other._size;
        } else {
            for (size_type i = 0; i < other._size; ++i)
                emplace_back(other._data[i]);
        }
        return *this;
    }

    // move assign
    Vector& operator=(Vector&& other) noexcept {
        if (this == &other) return *this;
        clear();
        if (std::allocator_traits<Alloc>::propagate_on_container_move_assignment::value) {
            _alloc = std::move(other._alloc);
        }
        _data = other._data;
        _size = other._size;
        _capacity = other._capacity;
        other._data = nullptr; other._size = 0; other._capacity = 0;
        return *this;
    }

    ~Vector() {
        clear();
        if (_data) {
            std::allocator_traits<Alloc>::deallocate(_alloc, _data, _capacity);
            _data = nullptr;
        }
    }

    void pop_back() {
        if (_size == 0) return;
        --_size;
        if constexpr (!std::is_trivially_destructible_v<T>) {
            std::allocator_traits<Alloc>::destroy(_alloc, &_data[_size]);
        }
    }

    void clear() noexcept {
        if constexpr (!std::is_trivially_destructible_v<T>) {
            for (size_type i = 0; i < _size; ++i)
                std::allocator_traits<Alloc>::destroy(_alloc, &_data[i]);
        }
        _size = 0;
    }

    // element access
    reference operator[](size_type idx) { return _data[idx]; }
    const_reference operator[](size_type idx) const { return _data[idx]; }

    reference at(size_type idx) {
        if (idx >= _size) throw std::out_of_range("Vector::at: index out of range");
        return _data[idx];
    }
    const_reference at(size_type idx) const {
        if (idx >= _size) throw std::out_of_range("Vector::at: index out of range");
        return _data[idx];
    }

    reference front() { return _data[0]; }
    const_reference front() const { return _data[0]; }
    reference back() { return _data[_size - 1]; }
    const_reference back() const { return _data[_size - 1]; }

    pointer data() noexcept { return _data; }
    const_pointer data() const noexcept { return _data; }

    // capacity
    bool empty() const noexcept { return _size == 0; }
    size_type size() const noexcept { return _size; }
    size_type capacity() const noexcept { return _capacity; }

    void reserve(size_type new_cap) {
        if (new_cap <= _capacity) return;
        reallocate(new_cap);
    }

    void shrink_to_fit() {
        if (_size == _capacity) return;
        if (_size == 0) {
            clear();
            if (_data) {
                std::allocator_traits<Alloc>::deallocate(_alloc, _data, _capacity);
                _data = nullptr; _capacity = 0;
            }
            return;
        }
        reallocate(_size);
    }

    // Optimized push_back for better performance
    void push_back(const T& value) {
        if (_size == _capacity) [[unlikely]] {
            grow();
        }
        if constexpr (std::is_trivially_copyable_v<T>) {
            _data[_size] = value;
        } else {
            std::allocator_traits<Alloc>::construct(_alloc, &_data[_size], value);
        }
        ++_size;
    }

    void push_back(T&& value) {
        if (_size == _capacity) [[unlikely]] {
            grow();
        }
        if constexpr (std::is_trivially_copyable_v<T>) {
            _data[_size] = std::move(value);
        } else {
            std::allocator_traits<Alloc>::construct(_alloc, &_data[_size], std::move(value));
        }
        ++_size;
    }

    template<typename... Args>
    reference emplace_back(Args&&... args) {
        if (_size == _capacity) [[unlikely]] {
            grow();
        }
        pointer spot = &_data[_size];
        if constexpr (sizeof...(args) == 1 && std::is_trivially_copyable_v<T>) {
            *spot = T(std::forward<Args>(args)...);
        } else {
            std::allocator_traits<Alloc>::construct(_alloc, spot, std::forward<Args>(args)...);
        }
        ++_size;
        return *spot;
    }

    iterator insert(const_iterator pos, const T& value) {
        size_type idx = pos - _data;
        if (_size == _capacity) grow();
        // shift right
        for (size_type i = _size; i > idx; --i) {
            std::allocator_traits<Alloc>::construct(_alloc, &_data[i], std::move(_data[i - 1]));
            std::allocator_traits<Alloc>::destroy(_alloc, &_data[i - 1]);
        }
        std::allocator_traits<Alloc>::construct(_alloc, &_data[idx], value);
        ++_size;
        return &_data[idx];
    }

    iterator erase(const_iterator pos) {
        size_type idx = pos - _data;
        if (idx >= _size) return end();
        std::allocator_traits<Alloc>::destroy(_alloc, &_data[idx]);
        for (size_type i = idx; i + 1 < _size; ++i) {
            std::allocator_traits<Alloc>::construct(_alloc, &_data[i], std::move(_data[i + 1]));
            std::allocator_traits<Alloc>::destroy(_alloc, &_data[i + 1]);
        }
        --_size;
        return &_data[idx];
    }

    void resize(size_type new_size) {
        if (new_size < _size) {
            for (size_type i = new_size; i < _size; ++i)
                std::allocator_traits<Alloc>::destroy(_alloc, &_data[i]);
            _size = new_size;
        } else if (new_size > _size) {
            reserve(new_size);
            for (size_type i = _size; i < new_size; ++i)
                std::allocator_traits<Alloc>::construct(_alloc, &_data[i]);
            _size = new_size;
        }
    }

    void swap(Vector& other) noexcept {
        using std::swap;
        swap(_alloc, other._alloc);
        swap(_data, other._data);
        swap(_size, other._size);
        swap(_capacity, other._capacity);
    }

    // iterators
    iterator begin() noexcept { return _data; }
    const_iterator begin() const noexcept { return _data; }
    iterator end() noexcept { return _data + _size; }
    const_iterator end() const noexcept { return _data + _size; }

private:
    allocator_type _alloc;
    pointer _data;
    size_type _size;
    size_type _capacity;

    // Improved growth strategy with better capacity calculation
    void grow() {
        size_type new_cap;
        if (_capacity == 0) {
            new_cap = 1;
        } else if (_capacity < 1024) {
            new_cap = _capacity * 2;  // Double for small sizes
        } else {
            new_cap = _capacity + _capacity / 2;  // 1.5x growth for larger sizes
        }
        reallocate(new_cap);
    }

    // Optimized reallocate with fast path for trivial types
    void reallocate(size_type new_cap) {
        pointer new_block = std::allocator_traits<Alloc>::allocate(_alloc, new_cap);
        
        if constexpr (is_trivially_relocatable) {
            // Fast path: use memcpy for trivially copyable types
            if (_data && _size > 0) {
                std::memcpy(new_block, _data, _size * sizeof(T));
            }
        } else {
            // Slow path: construct/destroy individual elements
            size_type i = 0;
            try {
                for (; i < _size; ++i) {
                    std::allocator_traits<Alloc>::construct(_alloc, &new_block[i], 
                                                          std::move_if_noexcept(_data[i]));
                }
            } catch (...) {
                // rollback constructed objects
                for (size_type j = 0; j < i; ++j)
                    std::allocator_traits<Alloc>::destroy(_alloc, &new_block[j]);
                std::allocator_traits<Alloc>::deallocate(_alloc, new_block, new_cap);
                throw;
            }
            // destroy old elements
            for (size_type j = 0; j < _size; ++j)
                std::allocator_traits<Alloc>::destroy(_alloc, &_data[j]);
        }
        
        if (_data) {
            std::allocator_traits<Alloc>::deallocate(_alloc, _data, _capacity);
        }

        _data = new_block;
        _capacity = new_cap;
    }
};

int main() {
    // ====== Basic functionality test ======
    Vector<int> v;
    for (int i = 1; i <= 8; ++i) v.push_back(i);
    std::cout << "Custom Vector -> size: " << v.size() 
              << ", capacity: " << v.capacity() << "\n";

    v.pop_back();
    v.emplace_back(42);
    for (auto &x : v) std::cout << x << " ";
    std::cout << "\n";

    Vector<std::string> svec = {"hello", "world"};
    svec.insert(svec.begin() + 1, "inserted");
    for (auto &s : svec) std::cout << s << " ";
    std::cout << "\n";

    // ====== Benchmarking ======
    constexpr size_t N = 10'000'00; // 1 million

    {
        Vector<int> myVec;
        auto start = std::chrono::high_resolution_clock::now();
        for (size_t i = 0; i < N; ++i) {
            myVec.push_back(static_cast<int>(i));
        }
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> elapsed = end - start;
        std::cout << "[Custom Vector] push_back " << N 
                  << " ints took " << elapsed.count() << " seconds\n";
    }

    {
        std::vector<int> stdVec;
        auto start = std::chrono::high_resolution_clock::now();
        for (size_t i = 0; i < N; ++i) {
            stdVec.push_back(static_cast<int>(i));
        }
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> elapsed = end - start;
        std::cout << "[std::vector]   push_back " << N 
                  << " ints took " << elapsed.count() << " seconds\n";
    }

    return 0;
}
