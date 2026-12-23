// Colours, application style sheet and vector icons.
#pragma once
#include <QColor>
#include <QIcon>

class QApplication;

namespace rm {

namespace color {
inline const QColor navy{0x17, 0x30, 0x4f};
inline const QColor blue{0x1f, 0x62, 0xc8};
inline const QColor green{0x14, 0xa8, 0x2c};
inline const QColor red{0xd6, 0x3c, 0x40};
inline const QColor amber{0xf0, 0xa3, 0x1c};
inline const QColor grey{0x8a, 0x8a, 0x8a};
inline const QColor line{0x9a, 0xa7, 0xbd};
inline const QColor border{0xd3, 0xd8, 0xe0};
inline const QColor canvas{0xfa, 0xfa, 0xfa};
} // namespace color

void applyTheme(QApplication &app);

enum class Glyph {
    NewFile, Open, Save, Undo, Redo, Quit, Info,
    Structure, ComponentAdd, ComponentEdit, ComponentDelete,
    Requirement, RequirementAdd, Test, TestAdd, Duplicate, Delete,
    TraceUp, LinkTest, Draft, Reviewed, Approved,
    NotRun, Passed, Failed, Blocked,
    Verify, RecordEdit, RecordDelete, Report,
    Matrix, Specification, Checks, Excel, Word
};

// Drawn at any size, so icons stay sharp on every display. `onDark` suits the navigation bar.
QIcon glyph(Glyph g, bool onDark = false);

} // namespace rm
