#pragma once
#include "Widgets.h"

#include <QLineEdit>

class QScrollArea;

namespace rm {

class TestsPage : public Page {
    Q_OBJECT
public:
    explicit TestsPage(Project &project, QWidget *parent = nullptr);
    void refresh() override;
    void showItem(const QString &id);
    void addNew();
    void editTitle() { m_title->setFocus(); }
    void remove();
    void editRequirements();
    void commit() override { rename(); }
    QString currentId() const override { return m_current; }

private:
    QWidget *buildEditor();
    void load();
    void store(const QString &field = {}); // the field name, for fields that are typed in
    void rename();
    void refreshTable();

    ItemTable *m_table;
    QLineEdit *m_search;
    QScrollArea *m_editor;
    QLineEdit *m_id, *m_title;
    QPlainTextEdit *m_procedure, *m_expected;
    ComboBox *m_component, *m_method;
    QLabel *m_status;
    LinkList *m_requirements;

    QString m_current;
    bool m_loading = false;
};

} // namespace rm
