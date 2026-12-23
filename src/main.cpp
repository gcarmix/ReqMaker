#include "gui/MainWindow.h"
#include "gui/Theme.h"

#include <QApplication>
#include <QIcon>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("ReqMaker"));
    QApplication::setApplicationVersion(QStringLiteral(REQMAKER_VERSION));
    QApplication::setWindowIcon(QIcon(QStringLiteral(":/reqmaker.png")));
    rm::applyTheme(app);

    rm::MainWindow window;
    window.show();
    const QStringList args = QApplication::arguments();
    if (args.size() > 1)
        window.openFile(args.at(1));
    return QApplication::exec();
}
