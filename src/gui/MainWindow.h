#pragma once
#include "core/Project.h"

#include <QElapsedTimer>
#include <QMainWindow>
#include <memory>

class QAction;
class QMenu;
class QSettings;
class QLabel;
class QSlider;
class QSplitter;
class QStackedWidget;
class QButtonGroup;
class QTreeWidget;
class QTreeWidgetItem;

namespace rm {

class ChecksPage;
class DocumentPage;
class Page;
class RequirementsPage;
class Ribbon;
class StructurePage;
class TestsPage;
class TracePage;
class VerificationPage;

struct Snapshot {
    Project project;
    int revision = 0;
};

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

    bool openFile(const QString &path);
    void openRequested(const QString &path); // by the desktop while running; offers to save first
    const Project &project() const { return m_project; }

protected:
    void closeEvent(QCloseEvent *event) override;
    bool eventFilter(QObject *object, QEvent *event) override;

private:
    void buildCommands();
    QWidget *buildNavigation();
    void buildStatusBar();
    void showPage(Page *page);
    Page *currentPage() const;
    void updateActions();
    void updateStatus();
    void setProject(const Project &p, const QString &path);
    void setModified(const QString &mergeKey = {}); // records an undo step
    void setNeverSaved(); // the project differs from any file, though nothing can be undone
    void undo();
    void redo();
    void restore(QList<Snapshot> &from, QList<Snapshot> &to);
    void updateTitle();
    bool confirmDiscard(); // offers to save; false if the user cancels

    void newProject();
    void open();
    bool save();
    bool saveAs();
    bool saveTo(const QString &path);
    void addRecent(const QString &path);
    void updateRecentMenu();

    void editProject();
    void addComponent();
    void editComponent();
    void removeComponent();
    void selectComponent(const QString &code);
    void rebuildTree(const QString &select);
    QString currentComponent() const; // empty: whole project
    void scopeChanged();
    void refreshPage();
    void navigate(const QString &id);

    void exportExcel();
    void exportSpecification();
    void exportReport();
    QString askExportPath(const QString &title, const QString &suggestion, const QString &filter, const QString &suffix);
    void exportDone(bool ok, const QString &path, const QString &error);

    Project m_project;
    // Undo history. Copies share unchanged data, so a snapshot is cheap.
    QList<Snapshot> m_undoStack, m_redoStack;
    Snapshot m_current; // equal to m_project, except while a change is being made
    int m_lastRevision = 0, m_savedRevision = 0;
    QString m_mergeKey;
    QElapsedTimer m_sinceEdit;
    QString m_path;
    std::unique_ptr<QSettings> m_settings;

    QTreeWidget *m_tree;
    QSplitter *m_splitter;
    QStackedWidget *m_pages;
    QButtonGroup *m_navigation;
    Ribbon *m_ribbon;
    int m_projectTab, m_requirementTab, m_testTab, m_verificationTab, m_exportTab;
    StructurePage *m_structure;
    RequirementsPage *m_requirements;
    TestsPage *m_tests;
    VerificationPage *m_verification;
    TracePage *m_trace;
    DocumentPage *m_document;
    ChecksPage *m_checks;
    QMenu *m_recentMenu;
    QAction *m_undo, *m_redo;
    QAction *m_addComponent, *m_editComponent, *m_removeComponent;
    QAction *m_editRecord, *m_deleteRecord;
    QList<QAction *> m_requirementActions, m_testActions;             // need a selected item
    QList<QAction *> m_requirementStatusActions, m_resultActions; // data() is the status key
    QLabel *m_summary, *m_fileLabel, *m_zoomLabel;
    QSlider *m_zoom;
};

} // namespace rm
