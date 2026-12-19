#pragma once

#include <cassert>
#include <cstddef>
#include <cstdlib>
#include <new>
#include <utility>

template <typename T>
class Array final {
public:
    // Итератор хранит указатель на текущий элемент,
    // количество оставшихся элементов и направление обхода.
    class Iterator final {
    public:
        const T& get() const {
            assert(remaining_ > 0);
            return *current_;
        }

        void set(const T& value) {
            assert(remaining_ > 0);
            *current_ = value;
        }

        void next() {
            assert(hasNext());
            if (hasNext()) {
                current_ += step_;
                --remaining_;
            }
        }

        // true, если после текущего элемента есть ещё один.
        bool hasNext() const {
            return remaining_ > 1;
        }

    private:
        friend class Array;

        Iterator(T* current, int remaining, int step)
            : current_(current), remaining_(remaining), step_(step) {
        }

        T* current_;
        int remaining_;
        int step_;
    };

    class ConstIterator final {
    public:
        const T& get() const {
            assert(remaining_ > 0);
            return *current_;
        }

        void next() {
            assert(hasNext());
            if (hasNext()) {
                current_ += step_;
                --remaining_;
            }
        }

        bool hasNext() const {
            return remaining_ > 1;
        }

    private:
        friend class Array;

        ConstIterator(const T* current, int remaining, int step)
            : current_(current), remaining_(remaining), step_(step) {
        }

        const T* current_;
        int remaining_;
        int step_;
    };

    Array() : Array(8) {
    }

    explicit Array(int capacity)
        : data_(allocate(capacity > 0 ? capacity : 1)),
        capacity_(capacity > 0 ? capacity : 1) {
    }

    // Глубокое копирование: у нового массива свой блок памяти.
    Array(const Array& other) : Array(other.capacity_) {
        try {
            for (; size_ < other.size_; ++size_) {
                construct(data_ + size_, other.data_[size_]);
            }
        }
        catch (...) {
            destroyElements(data_, size_);
            std::free(data_);
            data_ = nullptr;
            capacity_ = 0;
            throw;
        }
    }

    // Перемещение: забираем указатель, а не копируем элементы.
    Array(Array&& other) noexcept
        : data_(other.data_), size_(other.size_), capacity_(other.capacity_) {
        other.data_ = nullptr;
        other.size_ = 0;
        other.capacity_ = 0;
    }

    ~Array() {
        destroyAndFree();
    }

    // Copy-and-swap: сначала создаём копию, затем меняемся содержимым.
    Array& operator=(const Array& other) {
        if (this != &other) {
            Array temp(other);
            swap(temp);
        }
        return *this;
    }

    Array& operator=(Array&& other) noexcept {
        if (this != &other) {
            Array temp(std::move(other));
            swap(temp);
        }
        return *this;
    }

    int insert(const T& value) {
        return insert(size_, value);
    }

    int insert(int index, const T& value) {
        assert(index >= 0 && index <= size_);

        // value может ссылаться на элемент этого же массива:
        // a.insert(0, a[2]). Копия защищает значение от последующего
        // перераспределения памяти и сдвига элементов.
        T valueCopy(value);
        ensureCapacityForOne();

        if (index == size_) {
            // В сырой памяти создаём новый объект T.
            construct(data_ + size_, std::move_if_noexcept(valueCopy));
            ++size_;
            return index;
        }

        // Двигаемся справа налево. Каждый элемент переносится в сырую
        // ячейку справа через placement new, после чего старый объект
        // явно разрушается. Оператор присваивания типу T не нужен.
        for (int i = size_; i > index; --i) {
            construct(data_ + i, std::move_if_noexcept(data_[i - 1]));
            data_[i - 1].~T();
        }

        // После сдвига ячейка index не содержит живого объекта.
        construct(data_ + index, std::move_if_noexcept(valueCopy));
        ++size_;
        return index;
    }

    void remove(int index) {
        assert(index >= 0 && index < size_);

        // Освобождаем ячейку удаляемого элемента.
        data_[index].~T();

        // Двигаемся слева направо: следующий живой объект переносится
        // в уже освобождённую ячейку, а его старый объект разрушается.
        for (int i = index; i < size_ - 1; ++i) {
            construct(data_ + i, std::move_if_noexcept(data_[i + 1]));
            data_[i + 1].~T();
        }

        --size_;
        // Ёмкость специально не уменьшаем, как требует задание.
    }

    const T& operator[](int index) const {
        assert(index >= 0 && index < size_);
        return data_[index];
    }

    T& operator[](int index) {
        assert(index >= 0 && index < size_);
        return data_[index];
    }

    int size() const {
        return size_;
    }

    Iterator iterator() {
        return Iterator(data_, size_, 1);
    }

    ConstIterator iterator() const {
        return ConstIterator(data_, size_, 1);
    }

    Iterator reverseIterator() {
        return Iterator(size_ == 0 ? nullptr : data_ + size_ - 1, size_, -1);
    }

    ConstIterator reverseIterator() const {
        return ConstIterator(size_ == 0 ? nullptr : data_ + size_ - 1, size_, -1);
    }

    // Указатели на непрерывную память являются итераторами произвольного доступа.
    // Поэтому их можно передать в шаблонные алгоритмы сортировки и range-for.
    T* begin() noexcept {
        return data_;
    }

    T* end() noexcept {
        return size_ == 0 ? data_ : data_ + size_;
    }

    const T* begin() const noexcept {
        return data_;
    }

    const T* end() const noexcept {
        return size_ == 0 ? data_ : data_ + size_;
    }

    const T* cbegin() const noexcept {
        return begin();
    }

    const T* cend() const noexcept {
        return end();
    }

private:
    static T* allocate(int capacity) {
        void* memory = std::malloc(static_cast<std::size_t>(capacity) * sizeof(T));
        if (memory == nullptr) {
            throw std::bad_alloc();
        }
        return static_cast<T*>(memory);
    }

    template <typename U>
    static void construct(T* destination, U&& value) {
        // placement new создаёт объект в уже выделенной сырой памяти.
        ::new (static_cast<void*>(destination)) T(std::forward<U>(value));
    }

    static void destroyElements(T* data, int count) noexcept {
        for (int i = 0; i < count; ++i) {
            data[i].~T();
        }
    }

    void destroyAndFree() noexcept {
        destroyElements(data_, size_);
        std::free(data_);
        data_ = nullptr;
        size_ = 0;
        capacity_ = 0;
    }

    void ensureCapacityForOne() {
        if (size_ < capacity_) {
            return;
        }

        // После перемещения capacity_ может быть равен нулю.
        const int newCapacity = capacity_ == 0 ? 8 : capacity_ * 2;
        reallocate(newCapacity);
    }

    void reallocate(int newCapacity) {
        T* newData = allocate(newCapacity);
        int constructed = 0;

        try {
            for (; constructed < size_; ++constructed) {
                // Если безопасное перемещение невозможно, move_if_noexcept
                // выберет копирование.
                construct(newData + constructed,
                    std::move_if_noexcept(data_[constructed]));
            }
        }
        catch (...) {
            destroyElements(newData, constructed);
            std::free(newData);
            throw;
        }

        destroyElements(data_, size_);
        std::free(data_);

        data_ = newData;
        capacity_ = newCapacity;
    }

    void swap(Array& other) noexcept {
        using std::swap;
        swap(data_, other.data_);
        swap(size_, other.size_);
        swap(capacity_, other.capacity_);
    }

    T* data_ = nullptr;
    int size_ = 0;
    int capacity_ = 0;
};