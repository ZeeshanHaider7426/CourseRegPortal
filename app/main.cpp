#include <QApplication>
#include <QMainWindow>
#include <QWidget>
#include <QVBoxLayout>
#include <QFormLayout>
#include <QComboBox>
#include <QPushButton>
#include <QPlainTextEdit>
#include <QTextCursor>
#include <QProcess>
#include <QLabel>
#include <QDir>
#include "common/data.hpp"

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    QMainWindow window;
    window.setWindowTitle("Course Registration Portal");
    auto *root = new QWidget(&window);
    auto *layout = new QVBoxLayout(root);
    auto *form = new QFormLayout;
    auto *students = new QComboBox(root);
    auto *courses = new QComboBox(root);
    auto *submit = new QPushButton("Register", root);
    auto *log = new QPlainTextEdit(root);
    log->setReadOnly(true);
    layout->addLayout(form);
    form->addRow("Student", students);
    form->addRow("Course", courses);
    layout->addWidget(submit);
    layout->addWidget(log);
    window.setCentralWidget(root);
    window.resize(760, 500);
    auto *process = new QProcess(&window);
    submit->setEnabled(false);
    try {
        for (const auto &s : loadStudents("app/data/students.csv"))
            students->addItem(QString::fromStdString(s.name), s.id);
        for (const auto &c : loadCourses("app/data/courses.csv"))
            courses->addItem(QString::fromStdString(c.code + " - " + c.name), c.id);
    } catch (const std::exception &e) {
        log->appendPlainText(QString::fromUtf8(e.what()));
        window.show(); return app.exec();
    }
    QObject::connect(process, &QProcess::readyReadStandardOutput, [&] {
        log->moveCursor(QTextCursor::End);
        log->insertPlainText(QString::fromUtf8(process->readAllStandardOutput()));
        log->moveCursor(QTextCursor::End);
    });
    QObject::connect(process, &QProcess::readyReadStandardError, [&] {
        log->appendPlainText(QString::fromUtf8(process->readAllStandardError()));
    });
    QObject::connect(process, &QProcess::started, [&] { submit->setEnabled(true); });
    QObject::connect(process, QOverload<int,QProcess::ExitStatus>::of(&QProcess::finished),
        [&](int code, QProcess::ExitStatus) { submit->setEnabled(false); log->appendPlainText(QString("Pipeline stopped (%1)").arg(code)); });
    QObject::connect(process, &QProcess::errorOccurred, [&](QProcess::ProcessError) {
        submit->setEnabled(false); log->appendPlainText(process->errorString());
    });
    QObject::connect(submit, &QPushButton::clicked, [&] {
        if (process->state() != QProcess::Running || students->currentIndex()<0 || courses->currentIndex()<0) return;
        QByteArray request = QByteArray::number(students->currentData().toInt()) + "\n" + QByteArray::number(courses->currentData().toInt()) + "\n";
        process->write(request);
    });
    QObject::connect(&app, &QCoreApplication::aboutToQuit, [&] {
        if (process->state() == QProcess::Running) {
            process->write("0\n"); process->waitForBytesWritten(500);
            if (!process->waitForFinished(7000)) { process->terminate(); if (!process->waitForFinished(2000)) { process->kill(); process->waitForFinished(1000); } }
        }
    });
    process->setWorkingDirectory(QDir::currentPath());
    process->start("bash", {"scripts/run.sh"});
    window.show();
    return app.exec();
}
