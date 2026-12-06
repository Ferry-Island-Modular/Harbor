#include <QApplication>
#include <QDir>
#include <QSysInfo>

#include "app/log.h"
#include "ui/main_window.h"
#include "ui/theme.h"

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    app.setOrganizationName("Ferry Island Modular");
    app.setApplicationName("Harbor");
    app.setApplicationVersion(HARBOR_VERSION);

    // Diagnostics go to a log file users can send us: the Windows build has no
    // console, so stderr is otherwise lost. AppLocalDataLocation depends on
    // the organization and application names set above.
    constexpr qint64 kMaxLogBytes = 1024 * 1024;
    fim::app::LogFile log(QDir(fim::app::DefaultLogDirectory()).filePath("harbor.log"),
                          kMaxLogBytes);
    fim::app::LogCapture log_capture(&log);
    qInfo("Harbor %s starting on %s (%s), Qt %s", HARBOR_VERSION,
          qPrintable(QSysInfo::prettyProductName()), qPrintable(QSysInfo::currentCpuArchitecture()),
          qVersion());

    fim::ui::ApplyAppTheme(app);

    fim::ui::MainWindow window;
    window.show();

    return app.exec();
}
