#include "data.hpp"
#include "log.hpp"

#include <fstream>
#include <sstream>
#include <stdexcept>

namespace {

std::vector<std::string> splitRow(const std::string& row)
{
    std::vector<std::string> fields;
    std::stringstream stream(row);
    std::string field;

    while (std::getline(stream, field, ','))
        fields.push_back(field);

    return fields;
}

template<typename T, typename Parser>
std::vector<T> loadRows(const std::string& path,
                        Parser parse)
{
    std::ifstream file(path);

    if (!file)
        throw std::runtime_error("Cannot open " + path);

    std::vector<T> records;
    std::string row;

    std::getline(file, row); // Skip CSV header.

    while (std::getline(file, row)) {
        if (!row.empty())
            records.push_back(parse(splitRow(row)));
    }

    return records;
}

}
std::vector<Course> loadCourses(const std::string& path)
{
    return loadRows<Course>(path, [](const auto& f) {
        if (f.size() != 4)
            throw std::runtime_error("Invalid course row");

        Course course{
            std::stoi(f[0]), f[1], f[2], std::stoi(f[3])
        };

        if (course.capacity < 1)
            throw std::runtime_error("Invalid capacity");

        return course;
    });
} 
std::vector<Student> loadStudents(const std::string& path)
{
    return loadRows<Student>(path, [](const auto& f) {
        if (f.size() != 3)
            throw std::runtime_error("Invalid student row");

        return Student{
            std::stoi(f[0]), f[1], std::stoi(f[2])
        };
    });
}
std::vector<TimeSlot> loadTimetable(const std::string& path)
{
    return loadRows<TimeSlot>(path, [](const auto& f) {
        if (f.size() != 4)
            throw std::runtime_error("Invalid timetable row");

        TimeSlot slot{
            std::stoi(f[0]), std::stoi(f[1]),
            std::stoi(f[2]), std::stoi(f[3])
        };

        if (slot.day < 1 || slot.day > 5 ||
            slot.startMinute < 0 ||
            slot.endMinute > 1440 ||
            slot.startMinute >= slot.endMinute)
            throw std::runtime_error("Invalid time slot");

        return slot;
    });
} 

