#pragma once
#include <cmath>
#include <optional>

// Оба курса заданы в рублях за единицу; отсутствующие и нулевые значения непригодны.
inline std::optional<double> convertAmount(double amount, double from, double to)
{
    if (!std::isfinite(amount) || !std::isfinite(from) || !std::isfinite(to)
            || amount < 0 || from <= 0 || to <= 0) return std::nullopt;
    const double result = amount * (from / to);
    if (!std::isfinite(result)) return std::nullopt;
    return result;
}
