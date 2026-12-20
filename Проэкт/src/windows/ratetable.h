#pragma once

class QWidget;
class Rates;

// Открывает окно управления SQLite; true, если пользователь сохранил правки.
bool showRateTable(QWidget *parent, Rates &rates);
