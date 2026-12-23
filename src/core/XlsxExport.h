#pragma once
#include "Trace.h"

namespace rm {

bool writeXlsx(const QVector<Table> &sheets, const QString &path, QString &error);
bool exportProjectXlsx(const Project &p, const QString &path, QString &error);

} // namespace rm
