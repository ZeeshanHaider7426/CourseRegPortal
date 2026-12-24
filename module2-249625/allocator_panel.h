// Member 2 panel: seats and wait-list of every course.
#pragma once
#include <QProgressBar>
#include <QPushButton>
#include <csignal>
#include <map>
#include "module_panel.h"
#include "data.hpp"

class AllocatorPanel : public ModulePanel {
public:
    explicit AllocatorPanel(const QString& root) {
        auto* refresh = new QPushButton("Refresh wait-list (SIGUSR2)");
        for (const auto& c : loadCourses("app/data/courses.csv")) {
            QString capacity = QString::number(c.capacity);
            rows[c.id] = addRow(table, {QString("%1 - %2").arg(c.id).arg(QString::fromStdString(c.code)),
                                        capacity, "0", capacity, "", ""});
            auto* bar = new QProgressBar;
            bar->setRange(0, c.capacity);
            bar->setValue(0);
            table->setCellWidget(rows[c.id], 5, bar);
        }
        layout->addWidget(refresh);
        layout->addWidget(table);
        layout->addWidget(log);
        log->setMaximumHeight(110);
        connect(refresh, &QPushButton::clicked, this, [this] {
            if (process.state() == QProcess::Running)
                ::kill(static_cast<pid_t>(process.processId()), SIGUSR2);
        });
        start(root, "allocator");
    }

protected:
    // Reads lines such as "  230: 0 | 1003".
    void handleLine(const QString& line) override {
        static const QRegularExpression seatLine("^\\s+(\\d+): (\\d+) \\|(.*)$");
        auto m = seatLine.match(line);
        if (!m.hasMatch()) return;
        auto found = rows.find(m.captured(1).toInt());
        if (found == rows.end()) return;
        int row = found->second;
        int capacity = table->item(row, 1)->text().toInt();
        int freeSeats = m.captured(2).toInt();
        table->item(row, 2)->setText(QString::number(capacity - freeSeats));
        table->item(row, 3)->setText(QString::number(freeSeats));
        table->item(row, 4)->setText(m.captured(3).trimmed());
        static_cast<QProgressBar*>(table->cellWidget(row, 5))->setValue(capacity - freeSeats);
    }

private:
    QTableWidget* table = makeTable({"Course", "Capacity", "Occupied", "Free", "Wait-list", "Occupancy"});
    std::map<int, int> rows;
};
