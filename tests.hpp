#pragma once
#include "variant_mine.hpp"
#include "../../json.hpp"

namespace TaskVariant {
struct TestCase {
    const char* name;
    std::vector<Number> sample;
    Statistics expected;
};

inline bool close_to(Number actual, Number expected) {
    if (expected == 0) {
        return actual == 0;
    }
    return std::abs(actual - expected) <= test_tolerance * std::abs(expected);
}

inline bool matches(const Statistics& actual, const Statistics& expected) {
    return actual.count == expected.count
        && close_to(actual.sum, expected.sum)
        && close_to(actual.mean, expected.mean)
        && actual.minimum == expected.minimum && actual.maximum == expected.maximum
        && close_to(actual.range, expected.range)
        && close_to(actual.median, expected.median)
        && actual.modes == expected.modes
        && close_to(actual.variance, expected.variance)
        && close_to(actual.stddev, expected.stddev);
}

inline bool rejects_sample(const std::vector<Number>& sample) {
    try {
        calculate_statistics(sample);
        return false;
    } catch (const std::invalid_argument&) {
        return true;
    }
}

inline std::string run_tests() {
    const std::vector<TestCase> cases{
        {"Контрольная выборка", {2, 4, 4, 6, 9},
         {5, 25, 5, 2, 9, 7, 4, {4}, 5.6L, 2.366431913239847L}},
        {"Четное число элементов", {4, 1, 3, 2},
         {4, 10, 2.5L, 1, 4, 3, 2.5L, {}, 1.25L, 1.118033988749895L}},
        {"Нечетное число элементов", {3, 5, 1, 4, 2},
         {5, 15, 3, 1, 5, 4, 3, {}, 2, 1.414213562373095L}},
        {"Отрицательные числа", {-5, -3, -1},
         {3, -9, -3, -5, -1, 4, -3, {}, 8.0L / 3, 1.632993161855452L}},
        {"Дробные числа", {1.5L, 2.5L, 3.5L},
         {3, 7.5L, 2.5L, 1.5L, 3.5L, 2, 2.5L, {}, 2.0L / 3, 0.816496580927726L}},
        {"Одинаковые элементы", {5, 5, 5, 5},
         {4, 20, 5, 5, 5, 0, 5, {5}, 0, 0}},
        {"Одинаковые дробные числа", {0.1L, 0.1L, 0.1L},
         {3, 0.3L, 0.1L, 0.1L, 0.1L, 0, 0.1L, {0.1L}, 0, 0}},
        {"Один элемент", {10},
         {1, 10, 10, 10, 10, 0, 10, {}, 0, 0}},
        {"Несколько мод", {2, 1, 3, 2, 1},
         {5, 9, 1.8L, 1, 3, 2, 2, {1, 2}, 0.56L, 0.7483314773547883L}},
        {"Дробные числа разных знаков", {-2.5L, -0.5L, 1.5L, 1.5L},
         {4, 0, 0, -2.5L, 1.5L, 4, 0.5L, {1.5L}, 2.75L, 1.6583123951777L}},
        {"Большие близкие числа", {1000000000001.L, 1000000000002.L, 1000000000003.L},
         {3, 3000000000006.L, 1000000000002.L, 1000000000001.L, 1000000000003.L,
          2, 1000000000002.L, {}, 2.0L / 3, 0.816496580927726L}},
        {"Взаимное погашение", {1e16L, 1, -1e16L},
         {3, 1, 1.0L / 3, -1e16L, 1e16L, 2e16L, 1, {}, 2e32L / 3, 8.16496580927726e15L}},
        {"Граничные значения", {1e150L, -1e150L},
         {2, 0, 0, -1e150L, 1e150L, 2e150L, 0, {}, 1e300L, 1e150L}}
    };
    const std::vector<TestCase> invalid_cases{
        {"Пустая выборка", {}, {}},
        {"Неконечное наблюдение", {std::numeric_limits<Number>::quiet_NaN()}, {}},
        {"Наблюдение за пределом", {1e151L}, {}},
        {"Превышен размер выборки", std::vector<Number>(max_sample_size + 1, 1), {}}
    };

    int passed = 0, total = 0;
    JArr entries;
    auto record = [&](const char* title, bool ok) {
        JObj item;
        item.int_("tc_id", ++total);
        item.str("name", title);
        item.str("status", ok ? "PASSED" : "FAILED");
        entries.add(item.str());
        if (ok) ++passed;
    };
    for (const auto& test : cases) {
        auto in = parse("{\"sample\":" + array_json(test.sample) + "}");
        record(test.name, validate(in).empty() && matches(calculate(in), test.expected));
    }
    for (const auto& test : invalid_cases)
        record(test.name, rejects_sample(test.sample));

    Input full{std::vector<Number>(max_sample_size, 1), {}};
    record("100000 единиц", validate(full).empty() && matches(calculate(full),
           {100000,100000,1,1,1,0,1,{1},0,0}));
    record("Нет sample", !validate(parse("{}")).empty());
    record("Строка вместо числа", !validate(parse(R"({"sample":[1,"3",5]})")).empty());

    JObj report;
    report.str("status", passed == total ? "success" : "failed");
    report.int_("total_tests", total);
    report.int_("passed", passed);
    report.int_("failed", total - passed);
    report.raw("test_cases", entries.str());
    return report.str();
}
} // namespace TaskVariant