// Base class: runs one module program and reads its output line by line.
// QProcess uses pipes and signals, so the window never freezes.
#pragma once
#include <QDir>
#include <QHeaderView>
#include <QLabel>
#include <QPlainTextEdit>
#include <QProcess>
#include <QRegularExpression>
#include <QTableWidget>
#include <QVBoxLayout>
#include <QWidget>
#include <unistd.h>

// Every module joins one process group (the extra feature).
class GroupProcess : public QProcess {
public:
    static inline pid_t group = 0;          // 0 = next child becomes leader
protected:
    void setupChildProcess() override { setpgid(0, group); }
};

class ModulePanel : public QWidget {
public:
    qint64 pid() const { return process.processId(); }
    bool running() const { return process.state() != QProcess::NotRunning; }
    void stop() {
        if (process.state() == QProcess::NotRunning) return;
        process.terminate();                       // SIGTERM: module cleans up
        if (!process.waitForFinished(3000)) process.kill();
    }

protected:
    GroupProcess process;
    QVBoxLayout* layout = new QVBoxLayout(this);
    QLabel* state = new QLabel("Starting...");
    QPlainTextEdit* log = new QPlainTextEdit;

    ModulePanel() {
        log->setReadOnly(true);
        layout->addWidget(state);
    }

    virtual void handleLine(const QString& line) = 0;

    static QTableWidget* makeTable(const QStringList& headers) {
        auto* table = new QTableWidget(0, headers.size());
        table->setHorizontalHeaderLabels(headers);
        table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        table->setEditTriggers(QAbstractItemView::NoEditTriggers);
        return table;
    }

    static int addRow(QTableWidget* table, const QStringList& cells) {
        int row = table->rowCount();
        table->insertRow(row);
        for (int c = 0; c < cells.size(); ++c)
            table->setItem(row, c, new QTableWidgetItem(cells[c]));
        return row;
    }

    void start(const QString& root, const QString& program, const QStringList& args = {}) {
        process.setWorkingDirectory(root);
        process.setProcessChannelMode(QProcess::MergedChannels);
        connect(&process, &QProcess::readyReadStandardOutput, this, [this] {
            while (process.canReadLine()) {
                QString line = QString::fromUtf8(process.readLine());
                line.chop(1);
                log->appendPlainText(line);
                handleLine(line);
            }
        });
        connect(&process, &QProcess::started, this, [this] { state->setText("Running"); });
        connect(&process, &QProcess::stateChanged, this, [this](QProcess::ProcessState s) {
            if (s == QProcess::NotRunning) state->setText("Stopped");
        });
        process.start(root + "/build/" + program, args);
        if (process.waitForStarted() && GroupProcess::group == 0)
            GroupProcess::group = process.processId();
    }
};
