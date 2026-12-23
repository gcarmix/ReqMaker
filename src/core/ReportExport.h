// Generates the Acceptance Test Report from the recorded test results.
#pragma once
#include "Project.h"

namespace rm {

struct ReportOptions {
    bool includeSubcomponents = true;
};

// Narrative texts are taken from the component's sections with these keys.
namespace report {
inline const QString assessment = QStringLiteral("atr.assessment");
inline const QString environment = QStringLiteral("atr.environment");
inline const QString recommendations = QStringLiteral("atr.recommendations");
inline const QString notes = QStringLiteral("atr.notes");
} // namespace report

bool exportAtr(const Project &p, const QString &componentCode, const ReportOptions &options, const QString &path,
               QString &error);

} // namespace rm
