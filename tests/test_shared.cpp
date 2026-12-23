#include "data.hpp"
#include "fifo.hpp"
#include "log.hpp"
#include "messages.hpp"
#include "paths.hpp"

#include <iostream>
#include <exception>

int main()
{
    try {
        auto courses = loadCourses("app/data/courses.csv");
        auto students = loadStudents("app/data/students.csv");
        auto slots = loadTimetable("app/data/timetable.csv");

        std::cout << "Courses: " << courses.size() << '\n';
        std::cout << "Students: " << students.size() << '\n';
        std::cout << "Time slots: " << slots.size() << '\n';

        if (!createFifo(Paths::registrationFifo))
            return 1;

        writeLog("Shared", "FIFO created successfully");

        if (!removeFifo(Paths::registrationFifo))
            return 1;

        std::cout << "Shared library test: PASS\n";
    }
    catch (const std::exception& error) {
        std::cerr << "Test failed: " << error.what() << '\n';
        return 1;
    }

    return 0;
}
