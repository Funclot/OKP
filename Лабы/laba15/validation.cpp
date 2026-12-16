#include "validation.h"
#include <QRegularExpression>
#include <QDebug>
#include <algorithm>
#include <numeric>

QValidator::State CodeValidator::validate(QString &input, int &position) const
{
    Q_UNUSED(position);
    static const QRegularExpression full("^[A-Z]{2}-[0-9]{4}$");
    static const QRegularExpression partial("^(?:[A-Z]{0,2}|[A-Z]{2}-[0-9]{0,4})$");
    input = input.toUpper();
    if (full.match(input).hasMatch()) return Acceptable;
    if (partial.match(input).hasMatch()) return Intermediate;
    return Invalid;
}

bool summarize(const QList<double> &values, Summary *out)
{
    Q_ASSERT_X(out, "summarize", "expected a valid output pointer");
    if (!out) {
        qCritical() << "Сводка: не передан указатель результата";
        return false;
    }
    if (values.isEmpty()) {
        qWarning() << "Сводка недоступна: нет записей";
        return false;
    }
    out->count = int(values.size());
    out->sum = std::accumulate(values.begin(), values.end(), 0.0);
    out->average = out->sum / out->count;
    const auto range = std::minmax_element(values.begin(), values.end());
    out->minimum = *range.first;
    out->maximum = *range.second;
    Q_ASSERT(out->minimum <= out->average + 1e-8 && out->average <= out->maximum + 1e-8);
    return true;
}
