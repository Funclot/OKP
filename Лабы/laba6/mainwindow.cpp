#include "mainwindow.h"
#include "drawingcanvas.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QDebug>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

MainWindow::MainWindow(QWidget *parent)
    : QWidget(parent), m_canvas(new DrawingCanvas(this)), m_status(new QLabel(this))
{
    setWindowTitle(QStringLiteral("ShapeEditor — лабораторная № 6"));
    resize(680, 560);
    auto *root = new QVBoxLayout(this);
    root->addWidget(m_canvas, 1);

    auto *tools = new QHBoxLayout;
    auto *group = new QButtonGroup(this);
    auto addTool = [&](const QString &text, const QString &name, Tool tool) {
        auto *button = new QPushButton(text, this);
        button->setCheckable(true);
        group->addButton(button);
        button->setChecked(tool == Tool::Line);
        tools->addWidget(button);
        connect(button, &QPushButton::clicked, this, [this, name, tool] {
            m_canvas->setTool(tool);
            m_toolName = name;
            refreshStatus();
        });
    };
    addTool(tr("Линия"), tr("линия"), Tool::Line);
    addTool(tr("Прямоугольник"), tr("прямоугольник"), Tool::Rect);
    addTool(tr("Эллипс"), tr("эллипс"), Tool::Ellipse);
    tools->addStretch();
    root->addLayout(tools);

    auto *colors = new QHBoxLayout;
    for (const QColor &color : {QColor(Qt::black), QColor("#e74c3c"),
                               QColor("#2ecc71"), QColor("#3498db")}) {
        auto *button = new QPushButton(this);
        button->setFixedSize(36, 24);
        button->setToolTip(color.name());
        button->setAccessibleName(color.name());
        button->setStyleSheet(QStringLiteral("background-color: %1;").arg(color.name()));
        colors->addWidget(button);
        connect(button, &QPushButton::clicked, this, [this, color] {
            m_canvas->setColor(color);
            m_color = color;
            refreshStatus();
        });
    }
    colors->addStretch();
    root->addLayout(colors);

    auto *actions = new QHBoxLayout;
    auto *aa = new QCheckBox(tr("Сглаживание (Antialiasing)"), this);
    aa->setChecked(true);
    auto *clear = new QPushButton(tr("Очистить"), this);
    actions->addWidget(aa);
    actions->addStretch();
    actions->addWidget(clear);
    root->addLayout(actions);
    root->addWidget(m_status);

    connect(aa, &QCheckBox::toggled, this, [this](bool on) {
        m_canvas->setAntialiasing(on);
        refreshStatus();
    });
    connect(clear, &QPushButton::clicked, m_canvas, &DrawingCanvas::clear);
    connect(m_canvas, &DrawingCanvas::shapesChanged, this, &MainWindow::refreshStatus);
    refreshStatus();
    qDebug() << "[INIT] ShapeEditor";
}

void MainWindow::refreshStatus()
{
    m_status->setText(tr("Инструмент: %1 | Цвет: %2 | Фигур: %3 | AA: %4")
        .arg(m_toolName, m_color.name())
        .arg(m_canvas->shapeCount())
        .arg(m_canvas->antialiasing() ? tr("вкл") : tr("выкл")));
}

