#pragma once
#include "Widgets.h"

#include <QDialog>

class QDateTimeEdit;
class QLineEdit;
class QScrollArea;
class QSettings;
class QTableWidget;

namespace rm {

// One execution of a test: result, when, by whom, and what was observed.
class RunDialog : public QDialog {
    Q_OBJECT
public:
    RunDialog(const TestCase &test, const TestRun &initial, bool isNew, QWidget *parent = nullptr);
    TestRun run() const;

private:
    TestRun m_initial;
    QDateTime m_shownTime;
    ComboBox *m_result;
    QDateTimeEdit *m_when;
    QLineEdit *m_tester, *m_witness, *m_version;
    QPlainTextEdit *m_actual;
};

// Records test results and keeps their history.
class VerificationPage : public Page {
    Q_OBJECT
public:
    VerificationPage(Project &project, QSettings &settings, QWidget *parent = nullptr);
    void refresh() override;
    QString currentId() const override { return m_current; }
    bool hasRecord() const; // whether a record can be edited or deleted
    void showItem(const QString &id);
    void record(const QString &result);
    void editRecord();
    void deleteRecord();

private:
    void load();
    int currentRun() const;

    QSettings &m_settings; // remembers the name of the tester
    ItemTable *m_table;
    ComboBox *m_statusFilter;
    QLabel *m_heading;
    QPlainTextEdit *m_procedure, *m_expected;
    QTableWidget *m_runs;
    LinkList *m_requirements;
    QScrollArea *m_details;
    QString m_current;
};

} // namespace rm
