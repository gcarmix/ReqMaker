// Small building blocks shared by the pages.
#pragma once
#include "core/Project.h"
#include "core/Standard.h"
#include "core/Trace.h"

#include <QAbstractTableModel>
#include <QComboBox>
#include <QLabel>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QSortFilterProxyModel>
#include <QTableView>

class QHBoxLayout;

namespace rm {

// Ignores the wheel unless focused, so that scrolling a form never changes its data.
class ComboBox : public QComboBox {
    Q_OBJECT
public:
    explicit ComboBox(const Choices &choices = {}, QWidget *parent = nullptr);
    void selectKey(const QString &key) { setCurrentIndex(findData(key)); }
    QString key() const { return currentData().toString(); }

protected:
    void wheelEvent(QWheelEvent *event) override;
};

QPlainTextEdit *makeTextEdit(int visibleLines, const QString &placeholder = {});

// Shows a Table. Refreshing with the same number of rows keeps selection and scroll position.
class TableModel : public QAbstractTableModel {
    Q_OBJECT
public:
    using QAbstractTableModel::QAbstractTableModel;
    void setTable(const Table &table);
    const Table &table() const { return m_table; }

    int rowCount(const QModelIndex &parent = {}) const override;
    int columnCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role) const override;

private:
    Table m_table;
};

// Text search over all columns, an optional exact match on one column, natural sorting of identifiers.
class TableFilter : public QSortFilterProxyModel {
    Q_OBJECT
public:
    explicit TableFilter(QObject *parent = nullptr);
    void setSearch(const QString &text);
    void setExact(int column, const QString &value); // empty value: no filter

protected:
    bool filterAcceptsRow(int row, const QModelIndex &parent) const override;
    bool lessThan(const QModelIndex &a, const QModelIndex &b) const override;

private:
    QString m_search, m_value;
    int m_column = -1;
};

// A sortable, searchable table whose first column is the item identifier.
class ItemTable : public QTableView {
    Q_OBJECT
public:
    explicit ItemTable(QWidget *parent = nullptr);
    void setTable(const Table &table);
    TableFilter *filter() const { return m_filter; }
    TableModel *source() const { return m_model; }
    QString currentId() const;
    bool selectId(const QString &id); // false if not listed or hidden by the filter

signals:
    void currentIdChanged(const QString &id);
    void idActivated(const QString &id);

private:
    TableModel *m_model;
    TableFilter *m_filter;
    bool m_updating = false;
};

// Titled list of linked items with an optional "Edit links" button; double-click navigates.
class LinkList : public QWidget {
    Q_OBJECT
public:
    LinkList(const QString &title, bool editable, QWidget *parent = nullptr);
    void addButton(const QString &text, const QString &toolTip); // beside "Edit links"; emits addRequested
    void setLinks(const Project &p, const QStringList &ids);

signals:
    void editRequested();
    void addRequested();
    void navigate(const QString &id);

private:
    QHBoxLayout *m_top;
    QLabel *m_title;
    QListWidget *m_list;
    QString m_caption;
};

QString itemLabel(const Project &p, const QString &id); // "ID  title", for requirements and tests

class Page : public QWidget {
    Q_OBJECT
public:
    explicit Page(Project &project, QWidget *parent = nullptr) : QWidget(parent), m_project(project) {}
    // Scope: a component code, or empty for the whole project.
    void setScope(const QString &code) { m_scope = code; }
    virtual void refresh() = 0;
    virtual void commit() {} // apply an edit that normally waits for the focus to move
    virtual QString currentId() const { return {}; }

signals:
    // Consecutive changes with the same non-empty key (typing in one field) are undone together.
    void modified(const QString &mergeKey = {});
    void selectionChanged();
    void navigate(const QString &id); // ask the main window to show a requirement or a test

protected:
    Project &m_project;
    QString m_scope;
};

} // namespace rm
