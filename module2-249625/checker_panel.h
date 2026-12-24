// Member 2 panel: confirmed timetable slots and detected clashes.
#pragma once
#include <QComboBox>
#include "module_panel.h"

class CheckerPanel : public ModulePanel {
public:
    explicit CheckerPanel(const QString& root) {
        layout->addWidget(new QLabel("Confirmed timetable"));
        layout->addWidget(timetable);
        layout->addWidget(new QLabel("Clashes"));
        layout->addWidget(clashes);
        layout->addWidget(new QLabel("Weekly view"));
        layout->addWidget(who);
        QStringList hours;
        for (int h = 8; h < 18; ++h) hours << QString("%1:00").arg(h);
        week->setRowCount(hours.size());
        week->setVerticalHeaderLabels(hours);
        layout->addWidget(week, 3);
        log->setMaximumHeight(60);
        timetable->setMaximumHeight(110);
        clashes->setMaximumHeight(90);
        week->setMinimumHeight(230);
        week->verticalHeader()->setDefaultSectionSize(22);
        connect(who, &QComboBox::currentTextChanged, this, [this] { draw(); });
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
        if (!last.hasMatch()) return;
        addRow(timetable, {o.captured(1), last.captured(1), last.captured(2),
                           clock(last.captured(3)) + " - " + clock(last.captured(4))});
        if (who->findText(o.captured(1)) < 0) who->addItem(o.captured(1));
        draw();
    }

private:
    void draw() {                        // colour every hour a course covers
        week->clearContents();
        for (int r = 0; r < timetable->rowCount(); ++r) {
            if (timetable->item(r, 0)->text() != who->currentText()) continue;
            int day = timetable->item(r, 2)->text().toInt() - 1;
            QStringList t = timetable->item(r, 3)->text().split(" - ");
            auto minutes = [](const QString& s) {
                return s.section(':', 0, 0).toInt() * 60 + s.section(':', 1).toInt();
            };
            for (int h = 8; h < 18; ++h) {
                if (day < 0 || day > 4 || h * 60 >= minutes(t[1]) || (h + 1) * 60 <= minutes(t[0])) continue;
                auto* cell = new QTableWidgetItem("Course " + timetable->item(r, 1)->text());
                cell->setBackground(QColor("#c4b5fd"));
                week->setItem(h - 8, day, cell);
            }
        }
    }
    QComboBox* who = new QComboBox;
    QTableWidget* week = makeTable({"Mon", "Tue", "Wed", "Thu", "Fri"});
    static QString clock(const QString& minutes) {
        int m = minutes.toInt();
        return QString("%1:%2").arg(m / 60).arg(m % 60, 2, 10, QChar('0'));
    }
    QTableWidget* timetable = makeTable({"Student", "Course", "Day", "Time"});
    QTableWidget* clashes = makeTable({"Requested course", "Clashes with"});
};
