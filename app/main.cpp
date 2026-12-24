// Shared main window: one tab per module.
#include <QApplication>
#include <QMessageBox>
#include <QTabWidget>
#include <QTimer>
#include <csignal>
#include <cstdio>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>

#include "portal_panel.h"
#include "allocator_panel.h"
#include "checker_panel.h"

static volatile std::sig_atomic_t quitRequested = 0;
static void onSignal(int) { quitRequested = 1; }

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    // The program is in gui-build/, so the project root is one level up.
    const QString root = QDir(app.applicationDirPath() + "/..").absolutePath();
    QDir::setCurrent(root);

    // Same lock as scripts/run.sh, so the GUI and CLI never run together.
    int lock = open("/tmp/course-regportal.lock", O_CREAT | O_RDWR | O_CLOEXEC, 0666);
    if (lock < 0 || flock(lock, LOCK_EX | LOCK_NB) != 0) {
        QMessageBox::critical(nullptr, "Portal", "Another pipeline is already running.");
        return 1;
    }
    if (!QFile::exists(root + "/build/portal")) {
        QMessageBox::critical(nullptr, "Portal", "Run 'make' in the project root first.");
        return 1;
    }
    mkdir("/tmp/regportal", 0700);
    for (const char* name : {"registration_request", "allocation_result",
                             "clash_result", "allocation_ack"}) {
        unlink((std::string("/tmp/regportal/") + name + ".fifo").c_str());
    }

    QTabWidget window;
    auto* checker = new CheckerPanel(root);
    auto* allocator = new AllocatorPanel(root);
    auto* portal = new PortalPanel(root);
    window.addTab(portal, "Student Portal");
    window.addTab(allocator, "Seat Allocator");
    window.addTab(checker, "Clash Checker");
    window.setWindowTitle("University Course Registration Portal");
    window.resize(820, 560);
    window.show();

    std::signal(SIGINT, onSignal);
    std::signal(SIGTERM, onSignal);
    QTimer timer;
    QObject::connect(&timer, &QTimer::timeout, [&] { if (quitRequested) app.quit(); });
    timer.start(200);

    int code = app.exec();
    portal->stop();      // portal first, then the services it talks to
    allocator->stop();
    checker->stop();
    return code;
}
