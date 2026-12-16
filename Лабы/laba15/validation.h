#pragma once
#include <QValidator>
#include <QList>

class CodeValidator : public QValidator {
public:
    using QValidator::QValidator;
    State validate(QString &input, int &position) const override;
};

struct Summary {
    int count = 0;
    double sum = 0, average = 0, minimum = 0, maximum = 0;
};
bool summarize(const QList<double> &values, Summary *out);
