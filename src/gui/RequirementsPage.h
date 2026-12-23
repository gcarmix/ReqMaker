#pragma once
#include "Widgets.h"

class QCheckBox;
class QLineEdit;
class QScrollArea;

namespace rm {

class RequirementsPage : public Page {
    Q_OBJECT
public:
    explicit RequirementsPage(Project &project, QWidget *parent = nullptr);
    void refresh() override;
    void showItem(const QString &id); // clears the filters if they hide it
    void addNew();
    void duplicate();
    void remove();
    void editParents();
    void editTests();
    void addTest(); // creates a test that verifies the current requirement
    void setStatus(const QString &key) { m_status->selectKey(key); }
    void commit() override { rename(); }
    QString currentId() const override { return m_current; }

signals:
    void testAdded(const QString &id);

private:
    QWidget *buildEditor();
    void load();
    void store(const QString &field = {}); // the field name, for fields that are typed in
    void rename();
    void updateGroupField();
    void refreshTable();

    ItemTable *m_table;
    QLineEdit *m_search;
    ComboBox *m_typeFilter;
    QScrollArea *m_editor;

    QLineEdit *m_id, *m_title, *m_source;
    QPlainTextEdit *m_text, *m_rationale;
    ComboBox *m_component, *m_type, *m_group, *m_criticality, *m_status;
    QVector<QCheckBox *> m_methods;
    QLabel *m_verification;
    LinkList *m_parents, *m_derived, *m_tests;

    QString m_current;
    bool m_loading = false;
};

} // namespace rm
