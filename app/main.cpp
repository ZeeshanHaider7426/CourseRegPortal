// Shared main window: one tab per module.
#include <QApplication>
#include <QFile>
#include <QHBoxLayout>
#include <QMessageBox>
#include <QPushButton>
#include <QTextStream>
#include <QTimer>
#include <csignal>
#include <cstdio>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>

#include "supervisor.h"
#include "theme.h"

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
    app.setStyleSheet(THEME);

    QWidget window;
    auto* page = new QVBoxLayout(&window);
    auto* header = new QLabel("University Course Registration Portal");
    header->setObjectName("header");
    page->addWidget(header);

    // Summary cards and session controls.
    auto* cards = new QHBoxLayout;
    QLabel* card[3];
    const char* color[3] = {"green", "red", "orange"};
    for (int i = 0; i < 3; ++i) {
        card[i] = new QLabel;
        card[i]->setObjectName(color[i]);
        cards->addWidget(card[i]);
    }
    page->addLayout(cards);
    auto* bar = new QHBoxLayout;
    auto* stop = new QPushButton("■ Stop Session");
    auto* restart = new QPushButton("⟳ Restart Session");
    auto* save = new QPushButton("⬇ Export CSV");
    auto* status = new QLabel;
    for (auto* b : {stop, restart, save}) bar->addWidget(b);
    bar->addWidget(status, 1);
    page->addLayout(bar);
    auto* tabs = new QTabWidget;
    page->addWidget(tabs);

    Supervisor session(root, tabs);
    session.start();
    QString lastStop;
    session.onStopped = [&](qint64 ms) {
        lastStop = QString("Session stopped in %1 ms").arg(ms);
    };

    auto requests = [&] { return session.portal->findChild<QTableWidget*>(); };
    auto refresh = [&] {
        int count[3] = {0, 0, 0};
        auto* table = requests();
        for (int r = 0; r < table->rowCount(); ++r) {
            auto* cell = table->item(r, 2);
            if (!cell) continue;
            int kind = cell->text() == "REGISTERED" ? 0
                     : cell->text().startsWith("CONFLICT") ? 1
                     : cell->text() == "WAITLISTED" ? 2 : -1;
            if (kind < 0) continue;
            ++count[kind];
            const char* shade[3] = {"#a7f3d0", "#fecdd3", "#fde68a"};
            cell->setBackground(QColor(shade[kind]));
        }
        const char* title[3] = {"Registered", "Conflicts", "Wait-listed"};
        for (int i = 0; i < 3; ++i)
            card[i]->setText(QString("%1: %2").arg(title[i]).arg(count[i]));
        stop->setEnabled(session.active());
        restart->setEnabled(!session.active());
        status->setText(session.active()
            ? QString("● Group %1 | portal %2, allocator %3, checker %4")
                  .arg(GroupProcess::group).arg(session.portal->pid())
                  .arg(session.allocator->pid()).arg(session.checker->pid())
            : "○ " + lastStop);
    };
    QTimer view;
    QObject::connect(&view, &QTimer::timeout, refresh);
    view.start(200);

    QObject::connect(stop, &QPushButton::clicked, [&] { session.stop(); });
    QObject::connect(restart, &QPushButton::clicked, [&] { session.start(); });
    QObject::connect(save, &QPushButton::clicked, [&] {
        QFile file(root + "/registrations.csv");
        if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) return;
        QTextStream out(&file);
        out << "student,course,status\n";
        auto* table = requests();
        for (int r = 0; r < table->rowCount(); ++r)
            out << table->item(r, 0)->text() << ',' << table->item(r, 1)->text()
                << ',' << table->item(r, 2)->text() << '\n';
        lastStop = "";
        QMessageBox::information(&window, "Export", "Saved registrations.csv");
    });

    window.setWindowTitle("University Course Registration Portal");
    window.resize(1000, 900);
    refresh();
    window.show();

    std::signal(SIGINT, onSignal);
    std::signal(SIGTERM, onSignal);
    QTimer timer;
    QObject::connect(&timer, &QTimer::timeout, [&] { if (quitRequested) app.quit(); });
    timer.start(200);

    int code = app.exec();
    view.stop();
    session.shutdown();
    return code;
}
