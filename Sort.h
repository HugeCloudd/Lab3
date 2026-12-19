#pragma once

#include <cstddef>
#include <functional>
#include <utility>

namespace lab3 {

    // Порог выбирается по замерам на своём компьютере.
    // Значение 16 — только стартовый ориентир, а не «правильный ответ».
    static constexpr std::ptrdiff_t defaultInsertionThreshold = 16;

    // Собственный обмен через перемещение, без std::swap.
    template <typename T>
    void swapElements(T* left, T* right) {
        if (left == right) {
            return;
        }

        T temporary = std::move(*left);
        *left = std::move(*right);
        *right = std::move(temporary);
    }

    // Сортировка вставками. Диапазон: [first, last).
    template <typename T, typename Compare>
    void insertionSort(T* first, T* last, Compare comp) {
        if (first == last) {
            return;
        }

        for (T* current = first + 1; current != last; ++current) {
            T value = std::move(*current);
            T* hole = current;

            // Пока предыдущий элемент больше value, сдвигаем его вправо.
            while (hole != first && comp(value, *(hole - 1))) {
                *hole = std::move(*(hole - 1));
                --hole;
            }

            *hole = std::move(value);
        }
    }

    namespace detail {

        // Медиана первого, среднего и последнего элементов + разбиение Хоара.
        // Возвращает указатель на опорный элемент, уже стоящий на своём месте.
        template <typename T, typename Compare>
        T* partition(T* first, T* last, Compare comp) {
            T* middle = first + (last - first) / 2;
            T* lastValue = last - 1;

            // Упорядочиваем first, middle и lastValue.
            if (comp(*middle, *first)) {
                swapElements(first, middle);
            }
            if (comp(*lastValue, *first)) {
                swapElements(lastValue, first);
            }
            if (comp(*lastValue, *middle)) {
                swapElements(lastValue, middle);
            }

            // Прячем медиану перед последним элементом. Крайние элементы
            // служат барьерами, поэтому указатели не выйдут за границы.
            T* pivot = lastValue - 1;
            swapElements(middle, pivot);

            T* left = first;
            T* right = pivot;

            while (true) {
                do {
                    ++left;
                } while (comp(*left, *pivot));

                do {
                    --right;
                } while (comp(*pivot, *right));

                if (left >= right) {
                    break;
                }
                swapElements(left, right);
            }

            swapElements(left, pivot);
            return left;
        }

        template <typename T, typename Compare>
        void quickSortImpl(
            T* first,
            T* last,
            Compare comp,
            std::ptrdiff_t threshold) {

            // Разбиение применяется только к диапазону минимум из трёх элементов.
            while (last - first > threshold) {
                T* pivot = partition(first, last, comp);

                const std::ptrdiff_t leftSize = pivot - first;
                const std::ptrdiff_t rightSize = last - (pivot + 1);

                // Меньшую часть сортируем рекурсивно, а большую — продолжаем
                // обрабатывать в этом же цикле. Глубина рекурсии: O(log n).
                if (leftSize < rightSize) {
                    quickSortImpl(first, pivot, comp, threshold);
                    first = pivot + 1;
                }
                else {
                    quickSortImpl(pivot + 1, last, comp, threshold);
                    last = pivot;
                }
            }

            insertionSort(first, last, comp);
        }

    } // namespace detail

    // Вариант с явным порогом нужен для эксперимента.
    // threshold = 2 фактически отключает вставки для диапазонов от 3 элементов.
    template <typename T, typename Compare>
    void sort(
        T* first,
        T* last,
        Compare comp,
        std::ptrdiff_t insertionThreshold) {

        if (first == last) {
            return;
        }
        if (insertionThreshold < 2) {
            insertionThreshold = 2;
        }

        detail::quickSortImpl(first, last, comp, insertionThreshold);
    }

    // Точная сигнатура из задания.
    template <typename T, typename Compare>
    void sort(T* first, T* last, Compare comp) {
        sort(first, last, comp, defaultInsertionThreshold);
    }

    // Удобный вариант для сортировки по возрастанию.
    template <typename T>
    void sort(T* first, T* last) {
        sort(first, last, std::less<>{});
    }

} 