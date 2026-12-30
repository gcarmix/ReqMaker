#include "gui/MainWindow.h"
#include "gui/Theme.h"

#include <QApplication>
#include <QFileOpenEvent>
#include <QIcon>
#include <utility>

namespace {

// macOS passes a double-clicked file as an event, not as an argument.
class Application : public QApplication {
public:
    using QApplication::QApplication;

    void setWindow(rm::MainWindow *window)
    {
        m_window = window;
        if (window && !m_pending.isEmpty())
            window->openRequested(std::exchange(m_pending, {}));
    }

protected:
    bool event(QEvent *event) override
    {
        if (event->type() != QEvent::FileOpen)
            return QApplication::event(event);
        const QString path = static_cast<QFileOpenEvent *>(event)->file();
        if (m_window)
            m_window->openRequested(path);
        else
            m_pending = path;
        return true;
    }

private:
    rm::MainWindow *m_window = nullptr;
    QString m_pending;
};

} // namespace

int main(int argc, char *argv[])
{
    Application app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("ReqMaker"));
    QApplication::setApplicationVersion(QStringLiteral(REQMAKER_VERSION));
    QApplication::setWindowIcon(QIcon(QStringLiteral(":/reqmaker.png")));
    rm::applyTheme(app);

    rm::MainWindow window;
    window.show();
    const QStringList args = QApplication::arguments();
    if (args.size() > 1)
        window.openFile(args.at(1));
    app.setWindow(&window);
    const int result = QApplication::exec();
    app.setWindow(nullptr);
    return result;
}
