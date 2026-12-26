#pragma once
#include <algorithm>
#include <charconv>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

#include <cctype>
#include <string_view>

namespace TaskVariant {
using Number = long double;

constexpr int max_sample_size = 100000;
constexpr Number max_abs_value = 1e150L;
constexpr Number test_tolerance = 1e-13L;

struct Statistics {
    std::size_t count;
    Number sum, mean, minimum, maximum, range, median;
    std::vector<Number> modes;
    Number variance, stddev;
};
inline bool valid_observation(Number value) {
    return std::isfinite(value) && std::abs(value) <= max_abs_value;
}

struct Input {
    std::vector<Number> sample;
    std::string parse_error;
};

// Принимается объект с единственным полем sample. Проверяем весь документ.
inline Input parse(const std::string& body) {
    Input in;
    std::string_view rest(body);
    auto skip_space = [&]() {
        rest.remove_prefix(std::min(rest.size(), rest.find_first_not_of(" \r\n\t")));
    };
    auto take = [&](std::string_view token) {
        skip_space();
        if (rest.substr(0, token.size()) != token) return false;
        rest.remove_prefix(token.size());
        return true;
    };
    if (!take("{") || !take("\"sample\"") || !take(":") || !take("["))
        return {{}, "Expected an object with a sample array"};

    if (!take("]")) {
        do {
            skip_space();
            if (in.sample.size() == max_sample_size)
                return {{}, "Sample exceeds 100000 observations"};
            if (rest.empty() || (rest.front() != '-' && (rest.front() < '0' || rest.front() > '9')))
                return {{}, "Expected a JSON number in sample"};
            Number value{};
            auto end = rest.data() + rest.size();
            auto parsed = std::from_chars(rest.data(), end, value);
            if (parsed.ec != std::errc{})
                return {{}, "Invalid or unrepresentable number"};
            auto token = rest.substr(0, parsed.ptr - rest.data());
            if (token.front() == '-') token.remove_prefix(1);
            if (token.empty() || token.front() == '.' || token.back() == '.' ||
                (token.front() == '0' && token.size() > 1 && std::isdigit(token[1])) ||
                token.find(".e") != token.npos || token.find(".E") != token.npos)
                return {{}, "Invalid JSON number"};
            in.sample.push_back(value == 0 ? 0 : value);
            rest.remove_prefix(parsed.ptr - rest.data());
        } while (take(","));
        if (!take("]")) return {{}, "Expected end of array"};
    }
    if (!take("}")) return {{}, "Expected end of object"};
    skip_space();
    if (!rest.empty()) return {{}, "Unexpected data after object"};
    return in;
}

inline std::string validate(const Input& in) {
    if (!in.parse_error.empty()) return in.parse_error;
    if (in.sample.empty() || in.sample.size() > max_sample_size)
        return "Выборка должна содержать от 1 до 100000 наблюдений";
    if (!std::all_of(in.sample.begin(), in.sample.end(), valid_observation))
        return "Expected finite numbers with absolute value <= 1e150";
    return {};
}

inline Number calculate_sum(const std::vector<Number>& sample) {
    Number sum = 0;
    Number correction = 0;
    for (Number value : sample) {
        const Number next = sum + value;
        // Поправка возвращает вклад, потерянный при округлении суммы.
        if (std::abs(sum) >= std::abs(value)) {
            correction += (sum - next) + value;
        } else {
            correction += (value - next) + sum;
        }
        sum = next;
    }
    return sum + correction;
}

inline Number calculate_mean(Number sum, std::size_t count) {
    return sum / static_cast<Number>(count);
}

inline Number calculate_median(const std::vector<Number>& sorted) {
    const std::size_t middle = sorted.size() / 2;
    if (sorted.size() % 2 != 0) {
        return sorted[middle];
    }
    return (sorted[middle - 1] + sorted[middle]) / 2;
}

inline std::vector<Number> calculate_mode(const std::vector<Number>& sorted) {
    std::vector<Number> modes;
    std::size_t best_frequency = 1;
    std::size_t begin = 0;
    while (begin < sorted.size()) {
        std::size_t end = begin + 1;
        while (end < sorted.size() && sorted[end] == sorted[begin]) {
            ++end;
        }
        const std::size_t frequency = end - begin;
        if (frequency > best_frequency) {
            best_frequency = frequency;
            modes.clear();
        }
        if (frequency == best_frequency && frequency > 1) {
            modes.push_back(sorted[begin]);
        }
        begin = end;
    }
    return modes;
}

inline Number calculate_variance(const std::vector<Number>& sample, Number mean) {
    Number squares = 0;
    for (Number value : sample) {
        const Number deviation = value - mean;
        squares += deviation * deviation;
    }
    return squares / static_cast<Number>(sample.size());
}

inline Number calculate_stddev(Number variance) {
    return std::sqrt(variance);
}

inline Statistics calculate_statistics(const std::vector<Number>& sample) {
    if (sample.empty() || sample.size() > static_cast<std::size_t>(max_sample_size)) {
        throw std::invalid_argument("Размер выборки вне допустимого диапазона");
    }
    if (!std::all_of(sample.begin(), sample.end(), valid_observation)) {
        throw std::invalid_argument("Модуль наблюдения превышает предел или число неконечно");
    }

    std::vector<Number> sorted = sample;
    std::sort(sorted.begin(), sorted.end());
    const Number sum = calculate_sum(sample);
    const Number mean = (sorted.front() == sorted.back())
        ? sorted.front() : calculate_mean(sum, sample.size());
    const Number variance = calculate_variance(sample, mean);

    return {sample.size(), sum, mean, sorted.front(), sorted.back(),
            sorted.back() - sorted.front(), calculate_median(sorted),
            calculate_mode(sorted), variance, calculate_stddev(variance)};
}

using Output = Statistics;

inline Output calculate(const Input& in) {
    return calculate_statistics(in.sample);
}

inline std::string number(Number x) {
    if (!std::isfinite(x)) throw std::overflow_error("Non-finite statistic");
    char buffer[128];
    auto result = std::to_chars(buffer, buffer + sizeof(buffer), x, std::chars_format::general);
    if (result.ec != std::errc{}) throw std::runtime_error("Number conversion failed");
    return std::string(buffer, result.ptr);
}

inline std::string array_json(const std::vector<Number>& values) {
    std::string result = "[";
    for (Number value : values) {
        if (result.size() > 1) result += ',';
        result += number(value);
    }
    return result + "]";
}

inline std::string to_json(const Output& out) {
    return "{\"count\":" + std::to_string(out.count) +
           ",\"sum\":" + number(out.sum) + ",\"mean\":" + number(out.mean) +
           ",\"minimum\":" + number(out.minimum) + ",\"maximum\":" + number(out.maximum) +
           ",\"range\":" + number(out.range) + ",\"median\":" + number(out.median) +
           ",\"modes\":" + array_json(out.modes) + ",\"variance\":" + number(out.variance) +
           ",\"stddev\":" + number(out.stddev) + "}";
}
} // namespace TaskVariant