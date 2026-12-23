// Read-only pages: traceability matrices and project checks.
#pragma once
#include "Widgets.h"

namespace rm {

class TracePage : public Page {
    Q_OBJECT
public:
    explicit TracePage(Project &project, QWidget *parent = nullptr);
    void refresh() override;

private:
    ComboBox *m_view;
    ItemTable *m_table;
};

class ChecksPage : public Page {
    Q_OBJECT
public:
    explicit ChecksPage(Project &project, QWidget *parent = nullptr);
    void refresh() override;

private:
    QLabel *m_summary;
    ItemTable *m_table;
};

} // namespace rm
