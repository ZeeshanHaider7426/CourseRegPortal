// Member 2 panel: confirmed timetable slots and detected clashes.
#pragma once
#include "module_panel.h"

class CheckerPanel : public ModulePanel {
public:
    explicit CheckerPanel(const QString& root) {
        layout->addWidget(new QLabel("Confirmed timetable"));
        layout->addWidget(timetable);
        layout->addWidget(new QLabel("Clashes"));
        layout->addWidget(clashes);
        layout->addWidget(log);
        start(root, "checker");
    }

protected:
    void handleLine(const QString& line) override {
        static const QRegularExpression owner("timetable of (\\d+):");
        static const QRegularExpression slot("course (\\d+) \\(day (\\d+), (\\d+)-(\\d+)\\)");
        static const QRegularExpression clash("course (\\d+) clashes with (\\d+)");

        auto c = clash.match(line);
        if (c.hasMatch()) addRow(clashes, {c.captured(1), c.captured(2)});

        auto o = owner.match(line);
        if (!o.hasMatch()) return;
        // The line lists the whole timetable; only the last slot is new.
        auto it = slot.globalMatch(line);
        QRegularExpressionMatch last;
        while (it.hasNext()) last = it.next();
        if (last.hasMatch())
            addRow(timetable, {o.captured(1), last.captured(1), last.captured(2),
                               clock(last.captured(3)) + " - " + clock(last.captured(4))});
    }

private:
    static QString clock(const QString& minutes) {
        int m = minutes.toInt();
        return QString("%1:%2").arg(m / 60).arg(m % 60, 2, 10, QChar('0'));
    }
    QTableWidget* timetable = makeTable({"Student", "Course", "Day", "Time"});
    QTableWidget* clashes = makeTable({"Requested course", "Clashes with"});
};
