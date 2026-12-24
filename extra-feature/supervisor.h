// Extra feature: stop/restart all modules as ONE process group (killpg).
#pragma once
#include <QElapsedTimer>
#include <QTabWidget>
#include <QTimer>
#include <csignal>
#include <functional>
#include <unistd.h>
#include "portal_panel.h"
#include "allocator_panel.h"
#include "checker_panel.h"

class Supervisor {
public:
    PortalPanel* portal = nullptr;
    AllocatorPanel* allocator = nullptr;
    CheckerPanel* checker = nullptr;
    std::function<void(qint64)> onStopped;       // shutdown time in ms

    Supervisor(const QString& root, QTabWidget* tabs) : root(root), tabs(tabs) {
        QObject::connect(&watch, &QTimer::timeout, [this] { check(); });
    }

    bool active() const {
        return portal && (portal->running() || allocator->running() || checker->running());
    }

    void start() {
        if (active()) return;
        delete portal; delete allocator; delete checker;
        for (const char* n : {"registration_request", "allocation_result",
                              "clash_result", "allocation_ack"})
            unlink((std::string("/tmp/regportal/") + n + ".fifo").c_str());
        GroupProcess::group = 0;
        checker = new CheckerPanel(root);        // group leader
        allocator = new AllocatorPanel(root);
        portal = new PortalPanel(root);
        tabs->addTab(portal, "🎓  Student Portal");
        tabs->addTab(allocator, "💺  Seat Allocator");
        tabs->addTab(checker, "🗓  Clash Checker");
    }

    void stop() {                                // never blocks the GUI
        if (!active() || watch.isActive()) return;
        clock.start();
        killpg(GroupProcess::group, SIGINT);
        watch.start(5);
    }

    void shutdown() {                            // used when the window closes
        if (!active()) return;
        killpg(GroupProcess::group, SIGINT);
        portal->stop(); allocator->stop(); checker->stop();
    }

private:
    void check() {
        if (clock.elapsed() > 3000) killpg(GroupProcess::group, SIGKILL);
        if (active() || killpg(GroupProcess::group, 0) == 0) return;
        watch.stop();
        if (onStopped) onStopped(clock.elapsed());
    }

    QString root;
    QTabWidget* tabs;
    QTimer watch;
    QElapsedTimer clock;
};
