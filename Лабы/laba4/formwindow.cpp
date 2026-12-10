#include "formwindow.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDebug>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QIntValidator>
#include <QLabel>
#include <QPushButton>
#include <QResizeEvent>
#include <QVBoxLayout>

namespace {
constexpr int INITIAL_WIDTH = 660;
constexpr int INITIAL_HEIGHT = 490;
constexpr int SMALL_MARGIN = 8;
constexpr int LARGE_MARGIN = 20;
constexpr int SMALL_SPACE = 4;
constexpr int LARGE_SPACE = 10;
constexpr int MAX_AGE = 130;

QString policyName(QSizePolicy::Policy policy)
{
    switch (policy) {
    case QSizePolicy::Fixed: return QStringLiteral("Fixed");
    case QSizePolicy::Minimum: return QStringLiteral("Minimum");
    case QSizePolicy::Maximum: return QStringLiteral("Maximum");
    case QSizePolicy::Preferred: return QStringLiteral("Preferred");
    case QSizePolicy::Expanding: return QStringLiteral("Expanding");
    case QSizePolicy::MinimumExpanding: return QStringLiteral("MinimumExpanding");
    case QSizePolicy::Ignored: return QStringLiteral("Ignored");
    default: return QStringLiteral("Unknown");
    }
}
}

FormWindow::FormWindow(QWidget *parent) : QWidget(parent)
{
    setupUi();
    setComfortableMode();
    qDebug() << "[INIT] FormWindow";
}

FormWindow::~FormWindow()
{
    qDebug() << "[DESTROY] FormWindow";
}

// Форма и две панели размещены внутри вертикального layout.
void FormWindow::setupUi()
{
    setWindowTitle(QStringLiteral("ЛР4 — Адаптивная анкета"));
    resize(INITIAL_WIDTH, INITIAL_HEIGHT);

    m_root = new QVBoxLayout(this);
    m_root->addWidget(new QLabel(QStringLiteral("<b>Анкета</b>"), this));

    m_form = new QFormLayout;
    m_form->setContentsMargins(0, 0, 0, 0);
    m_form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    m_form->setFormAlignment(Qt::AlignTop | Qt::AlignLeft);
    m_root->addLayout(m_form, 1);

    m_name = new AdaptiveLineEdit(QStringLiteral("Имя"), this);
    m_name->setObjectName("name");
    m_name->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_name->setPlaceholderText(QStringLiteral("Иван Иванов"));
    m_form->addRow(QStringLiteral("&Имя:"), m_name);

    m_email = new AdaptiveLineEdit(QStringLiteral("Email"), this);
    m_email->setObjectName("email");
    m_email->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_email->setPlaceholderText(QStringLiteral("ivan@example.com"));
    m_form->addRow(QStringLiteral("&Email:"), m_email);

    m_age = new AdaptiveLineEdit(QStringLiteral("Возраст"), this);
    m_age->setObjectName("age");
    m_age->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    m_age->setValidator(new QIntValidator(0, MAX_AGE, m_age));
    m_age->setPlaceholderText(QStringLiteral("лет"));
    m_ageRow = new QHBoxLayout;
    m_ageRow->setContentsMargins(0, 0, 0, 0);
    m_ageRow->addWidget(m_age);
    m_ageRow->addStretch(1);
    m_form->addRow(QStringLiteral("&Возраст:"), m_ageRow);
    auto *ageLabel = qobject_cast<QLabel *>(m_form->labelForField(m_ageRow));
    if (ageLabel)
        ageLabel->setBuddy(m_age);

    m_country = new QComboBox(this);
    m_country->setObjectName("country");
    m_country->addItems({QStringLiteral("Россия"), QStringLiteral("Беларусь"),
                         QStringLiteral("Казахстан"), QStringLiteral("Другая")});
    m_country->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_form->addRow(QStringLiteral("&Страна:"), m_country);

    m_description = new AdaptiveTextEdit(QStringLiteral("Описание"), this);
    m_description->setObjectName("description");
    m_description->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    m_description->setPlaceholderText(QStringLiteral("Расскажите о себе…"));
    m_form->addRow(QStringLiteral("&Описание:"), m_description);

    m_agree = new QCheckBox(QStringLiteral("Я согласен с условиями"), this);
    m_agree->setObjectName("agree");
    m_agree->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    m_form->addRow(QString(), m_agree);
    m_fields = {m_name, m_email, m_age, m_country, m_description, m_agree};

    // Две короткие строки вместо одной широкой панели.
    auto *modes = new QHBoxLayout;
    auto *policies = new QHBoxLayout;
    auto *actions = new QHBoxLayout;
    auto addButton = [this](QHBoxLayout *row, const QString &text,
                            const char *name, auto slot) {
        auto *button = new QPushButton(text, this);
        button->setObjectName(name);
        row->addWidget(button);
        connect(button, &QPushButton::clicked, this, slot);
    };

    addButton(modes, QStringLiteral("Компактный"), "compact", &FormWindow::setCompactMode);
    addButton(modes, QStringLiteral("Развёрнутый"), "comfortable", &FormWindow::setComfortableMode);
    addButton(modes, QStringLiteral("Дамп политик"), "dumpPolicies", &FormWindow::dumpSizePolicies);
    addButton(modes, QStringLiteral("Дамп размеров"), "dumpSizes", &FormWindow::dumpSizes);
    modes->addStretch();
    m_root->addLayout(modes);

    addButton(policies, QStringLiteral("Описание: тянуть/фикс."), "toggleDescription",
              &FormWindow::toggleDescriptionPolicy);
    addButton(policies, QStringLiteral("Возраст: фикс./тянуть"), "toggleAge",
              &FormWindow::toggleAgePolicy);
    policies->addStretch();
    m_root->addLayout(policies);

    actions->addStretch();
    addButton(actions, QStringLiteral("ОК"), "ok", &FormWindow::acceptForm);
    addButton(actions, QStringLiteral("Отмена"), "cancel", &FormWindow::cancelForm);
    m_root->addLayout(actions);
}

void FormWindow::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    qDebug().noquote() << "[RESIZE] окно ->" << event->size();
}

// Внешние отступы меняются в одном месте, внутренние остаются нулевыми.
void FormWindow::setMargins(int margin, int space, const QString &mode)
{
    m_root->setContentsMargins(margin, margin, margin, margin);
    m_root->setSpacing(space);
    m_form->setSpacing(space);
    qDebug().noquote() << "[MARGIN]" << mode << "margins=" << margin << "spacing=" << space;
}

void FormWindow::setCompactMode()
{
    setMargins(SMALL_MARGIN, SMALL_SPACE, QStringLiteral("компактный"));
}

void FormWindow::setComfortableMode()
{
    setMargins(LARGE_MARGIN, LARGE_SPACE, QStringLiteral("развёрнутый"));
}

void FormWindow::toggleDescriptionPolicy()
{
    const auto policy = m_description->sizePolicy().verticalPolicy() == QSizePolicy::Fixed
                        ? QSizePolicy::Expanding : QSizePolicy::Fixed;
    m_description->setVerticalPolicy(policy);
    qDebug().noquote() << "[TOGGLE] описание вертикально ->" << policyName(policy);
}

// В растягиваемом режиме свободное место передаётся полю, а не пружине.
void FormWindow::toggleAgePolicy()
{
    const bool grow = m_age->sizePolicy().horizontalPolicy() == QSizePolicy::Fixed;
    const auto policy = grow ? QSizePolicy::Expanding : QSizePolicy::Fixed;
    m_age->setHorizontalPolicy(policy);
    m_ageRow->setStretch(0, grow ? 1 : 0);
    m_ageRow->setStretch(1, grow ? 0 : 1);
    qDebug().noquote() << "[TOGGLE] возраст горизонтально ->" << policyName(policy);
}

void FormWindow::dumpSizePolicies() const
{
    qDebug() << "[DUMP] политики";
    for (auto *field : m_fields) {
        const auto size = field->sizePolicy();
        qDebug().noquote() << field->objectName() << "horiz=" << policyName(size.horizontalPolicy())
                           << "vert=" << policyName(size.verticalPolicy());
    }
}

void FormWindow::dumpSizes() const
{
    qDebug() << "[DUMP] размеры";
    for (auto *field : m_fields) {
        qDebug().noquote() << field->objectName() << "cur=" << field->size()
                           << "hint=" << field->sizeHint() << "min=" << field->minimumSizeHint();
    }
}

void FormWindow::acceptForm()
{
    qDebug().noquote() << "[ACTION] ОК: имя=" << m_name->text() << "email=" << m_email->text()
                       << "возраст=" << m_age->text() << "страна=" << m_country->currentText()
                       << "согласие=" << m_agree->isChecked();
    close();
}

void FormWindow::cancelForm()
{
    qDebug().noquote() << "[ACTION] Отмена";
    close();
}
