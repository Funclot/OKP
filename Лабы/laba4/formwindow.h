#pragma once

#include "adaptivefield.h"
#include <QList>

class QCheckBox;
class QComboBox;
class QFormLayout;
class QHBoxLayout;
class QVBoxLayout;

// Анкета демонстрирует layout, пружины и изменение QSizePolicy.
class FormWindow : public QWidget
{
    Q_OBJECT

public:
    explicit FormWindow(QWidget *parent = nullptr);
    ~FormWindow() override;

protected:
    void resizeEvent(QResizeEvent *event) override;

private slots:
    void setCompactMode();
    void setComfortableMode();
    void toggleDescriptionPolicy();
    void toggleAgePolicy();
    void dumpSizePolicies() const;
    void dumpSizes() const;
    void acceptForm();
    void cancelForm();

private:
    void setupUi();
    void setMargins(int margin, int space, const QString &mode);

    AdaptiveLineEdit *m_name = nullptr;
    AdaptiveLineEdit *m_email = nullptr;
    AdaptiveLineEdit *m_age = nullptr;
    AdaptiveTextEdit *m_description = nullptr;
    QComboBox *m_country = nullptr;
    QCheckBox *m_agree = nullptr;
    QVBoxLayout *m_root = nullptr;
    QFormLayout *m_form = nullptr;
    QHBoxLayout *m_ageRow = nullptr;
    QList<QWidget *> m_fields;
};
