#ifndef DATA_HPP
#define DATA_HPP

#include <string>
#include <vector>

struct Course {
    int id;
    std::string code;
    std::string name;
    int capacity;
};

struct Student {
    int id;
    std::string name;
    int priority;
};

struct TimeSlot {
    int courseId;
    int day;
    int startMinute;
    int endMinute;
};

std::vector<Course> loadCourses(const std::string& path);
std::vector<Student> loadStudents(const std::string& path);
std::vector<TimeSlot> loadTimetable(const std::string& path);

#endif
