#pragma once
#include "Widgets.h"

#include <QDialog>
#include <QLineEdit>

class QCheckBox;
class QDialogButtonBox;

namespace rm {

class ProjectDialog : public QDialog {
    Q_OBJECT
public:
    explicit ProjectDialog(const ProjectInfo &info, QWidget *parent = nullptr);
    ProjectInfo info() const;

private:
    QLineEdit *m_name, *m_number, *m_version, *m_date, *m_contract, *m_cdrl, *m_classification;
    QPlainTextEdit *m_preparedFor, *m_preparedBy, *m_distribution;
};

class NewProjectDialog : public QDialog {
    Q_OBJECT
public:
    explicit NewProjectDialog(QWidget *parent = nullptr);
    Project project() const;

private:
    QLineEdit *m_name, *m_code, *m_system;
};

// Creates or edits a system, subsystem, HWCI or CSCI.
class ComponentDialog : public QDialog {
    Q_OBJECT
public:
    ComponentDialog(const Project &p, const Component &initial, const QString &originalCode, QWidget *parent = nullptr);
    Component component() const;

private:
    Component m_initial;
    QLineEdit *m_code, *m_name;
    ComboBox *m_kind;
    QPlainTextEdit *m_description;
};

// Scope and narrative texts of the Acceptance Test Report.
class ReportDialog : public QDialog {
    Q_OBJECT
public:
    ReportDialog(const Component &c, bool hasChildren, QWidget *parent = nullptr);
    bool includeSubcomponents() const;
    void applyTo(Component &c) const; // stores the texts in the project

private:
    QCheckBox *m_subcomponents;
    QVector<QPair<QString, QPlainTextEdit *>> m_texts;
};

// Searchable check list of requirements or tests.
class LinkDialog : public QDialog {
    Q_OBJECT
public:
    LinkDialog(const QString &title, const Project &p, const QStringList &candidates, const QStringList &checked,
               QWidget *parent = nullptr);
    QStringList checkedIds() const;

private:
    QListWidget *m_list;
};

} // namespace rm
