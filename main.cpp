#include "Array.h"
#include "Sort.h"

#include <algorithm>
#include <chrono>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#endif

void prepareRussianConsole() {
#ifdef _WIN32
    SetConsoleCP(CP_UTF8);
    SetConsoleOutputCP(CP_UTF8);
#endif
}

template <typename T>
void printArray(const T* first, const T* last) {
    for (; first != last; ++first) {
        std::cout << *first << ' ';
    }
    std::cout << '\n';
}

void demonstrateSorting() {
    int values[]{ 5, -2, 10, 0, 5, 1, -7, 3 };
    const int size = static_cast<int>(sizeof(values) / sizeof(values[0]));

    std::cout << "Исходный массив:       ";
    printArray(values, values + size);

    lab3::sort(values, values + size, [](int a, int b) { return a < b; });

    std::cout << "После QuickSort:       ";
    printArray(values, values + size);

    lab3::sort(values, values + size, std::greater<>{});
    std::cout << "По убыванию:           ";
    printArray(values, values + size);

    std::string words[]{ "груша", "яблоко", "апельсин", "банан" };
    lab3::sort(words, words + 4);
    std::cout << "Строки:                ";
    printArray(words, words + 4);

    // Задание со звёздочкой: сортировка Array<T> из Lab2.
    Array<int> customArray;
    for (int value : {7, 2, 9, 1, 2}) {
        customArray.insert(value);
    }
    lab3::sort(customArray.begin(), customArray.end());

    std::cout << "Array<T> из Lab2:      ";
    printArray(customArray.begin(), customArray.end());
}

struct Measurement {
    int size;
    double quickNanoseconds;
    double insertionNanoseconds;
};

template <typename Sorter>
double measureBatch(std::vector<std::vector<int>>& arrays, Sorter sorter) {
    const auto start = std::chrono::steady_clock::now();

    for (auto& array : arrays) {
        sorter(array);
    }

    const auto finish = std::chrono::steady_clock::now();
    const double total = std::chrono::duration<double, std::nano>(
        finish - start
    ).count();

    return total / static_cast<double>(arrays.size());
}

double median(std::vector<double> values) {
    std::sort(values.begin(), values.end());
    const std::size_t middle = values.size() / 2;

    if (values.size() % 2 == 0) {
        return (values[middle - 1] + values[middle]) / 2.0;
    }
    return values[middle];
}

std::vector<Measurement> runExperiment() {
    constexpr int minSize = 2;
    constexpr int maxSize = 64;
    constexpr int runsPerBatch = 400;
    constexpr int batches = 7;

    std::vector<Measurement> results;

    for (int size = minSize; size <= maxSize; ++size) {
        std::vector<int> original(static_cast<std::size_t>(size));
        for (int i = 0; i < size; ++i) {
            original[static_cast<std::size_t>(i)] = size - i;
        }

        std::vector<double> quickTimes;
        std::vector<double> insertionTimes;

        for (int batch = 0; batch < batches; ++batch) {
            // Обе сортировки получают одинаковые обратно отсортированные данные.
            std::vector<std::vector<int>> quickData(
                runsPerBatch, original
            );
            std::vector<std::vector<int>> insertionData(
                runsPerBatch, original
            );

            // Меняем очерёдность запуска, чтобы уменьшить влияние прогрева.
            if (batch % 2 == 0) {
                quickTimes.push_back(measureBatch(quickData, [](auto& values) {
                    // Чистый QuickSort: порог 2, без вставок на 3+ элементов.
                    lab3::sort(
                        values.data(),
                        values.data() + values.size(),
                        std::less<int>{},
                        2
                    );
                    }));
                insertionTimes.push_back(measureBatch(
                    insertionData,
                    [](auto& values) {
                        lab3::insertionSort(
                            values.data(),
                            values.data() + values.size(),
                            std::less<int>{}
                        );
                    }
                ));
            }
            else {
                insertionTimes.push_back(measureBatch(
                    insertionData,
                    [](auto& values) {
                        lab3::insertionSort(
                            values.data(),
                            values.data() + values.size(),
                            std::less<int>{}
                        );
                    }
                ));
                quickTimes.push_back(measureBatch(quickData, [](auto& values) {
                    lab3::sort(
                        values.data(),
                        values.data() + values.size(),
                        std::less<int>{},
                        2
                    );
                    }));
            }
        }

        results.push_back({
            size,
            median(quickTimes),
            median(insertionTimes)
            });
    }

    return results;
}

bool saveCsv(const std::string& filename, const std::vector<Measurement>& results) {
    std::ofstream output(filename);
    if (!output) {
        return false;
    }

    output << "size,quick_sort_ns,insertion_sort_ns\n";
    output << std::fixed << std::setprecision(2);

    for (const auto& result : results) {
        output << result.size << ','
            << result.quickNanoseconds << ','
            << result.insertionNanoseconds << '\n';
    }
    return true;
}

int estimateThreshold(const std::vector<Measurement>& results) {
    // Ищем не случайный одиночный выигрыш, а участок из пяти размеров,
    // на котором чистый QuickSort стабильно быстрее вставок.
    for (std::size_t i = 0; i + 4 < results.size(); ++i) {
        bool quickAlwaysWins = true;
        for (std::size_t j = i; j < i + 5; ++j) {
            if (results[j].quickNanoseconds >= results[j].insertionNanoseconds) {
                quickAlwaysWins = false;
                break;
            }
        }
        if (quickAlwaysWins) {
            return results[i].size;
        }
    }
    return -1;
}

int main() {
    prepareRussianConsole();

    std::cout << "ДЕМОНСТРАЦИЯ\n";
    demonstrateSorting();

    std::cout << "\nЗамеры на обратно отсортированных массивах...\n";
    const auto results = runExperiment();

    if (!saveCsv("results_reversed.csv", results)) {
        std::cout << "Не удалось сохранить results_reversed.csv\n";
        return 1;
    }

    std::cout << "\nРазмер | QuickSort, нс | Вставки, нс\n";
    for (int size : {4, 8, 16, 24, 32, 48, 64}) {
        const auto& result = results[static_cast<std::size_t>(size - 2)];
        std::cout << std::setw(6) << result.size << " | "
            << std::setw(13) << std::fixed << std::setprecision(0)
            << result.quickNanoseconds << " | "
            << result.insertionNanoseconds << '\n';
    }

    const int threshold = estimateThreshold(results);
    std::cout << "\nCSV сохранён: results_reversed.csv\n";
    if (threshold != -1) {
        std::cout << "Ориентир по этим замерам: около " << threshold
            << " элементов. Проверьте график и соседние точки.\n";
    }
    else {
        std::cout << "Устойчивое пересечение не найдено; повторите замер в Release x64.\n";
    }
    std::cout << "Для своих итоговых замеров используйте Release x64, не Debug.\n";

    return 0;
}
