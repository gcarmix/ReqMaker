#pragma once
#include "Widgets.h"

class QCheckBox;
class QPushButton;

namespace rm {

// Edits the narrative sections of the specification of one component.
class DocumentPage : public Page {
    Q_OBJECT
public:
    explicit DocumentPage(Project &project, QWidget *parent = nullptr);
    void refresh() override;
    bool guidance() const;

signals:
    void exportRequested();

private:
    QString componentCode() const; // the scope, or the system when the whole project is selected
    void loadSection();
    void store();
    void markSections();

    QLabel *m_heading, *m_guidance;
    QListWidget *m_sections;
    QPlainTextEdit *m_text;
    QCheckBox *m_withGuidance;
    QPushButton *m_export;
    bool m_loading = false;
};

} // namespace rm
