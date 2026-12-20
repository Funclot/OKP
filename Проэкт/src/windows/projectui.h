#pragma once
#include "rates.h"

class QWidget;
class ProjectUdpSync;
bool showProjectUdp(QWidget *parent, ProjectUdpSync &sync, Rates &rates, const Rate &selectedRate);
