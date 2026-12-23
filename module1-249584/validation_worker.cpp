#include <unistd.h>
#include <cerrno>
#include <iostream>
#include <algorithm>

#include "../app/common/data.hpp"
#include "../app/common/messages.hpp"

static bool readFull(int fd, void* buffer, size_t size) {
    char* p = static_cast<char*>(buffer);

    while (size > 0) {
        ssize_t n = read(fd, p, size);

        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return false;

        p += n;
        size -= n;
    }

    return true;
}

static bool writeFull(int fd, const void* buffer, size_t size) {
    const char* p = static_cast<const char*>(buffer);

    while (size > 0) {
        ssize_t n = write(fd, p, size);

        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return false;

        p += n;
        size -= n;
    }

    return true;
}

int main(int argc, char* argv[]) {
    if (argc != 3) return 1;

    RegistrationRequest request{};

    if (!readFull(STDIN_FILENO, &request, sizeof(request)))
        return 1;

    RegistrationStatus status = RegistrationStatus::ERROR;

    try {
        auto courses = loadCourses(argv[1]);
        auto students = loadStudents(argv[2]);

        auto student = std::find_if(
            students.begin(), students.end(),
            [&](const Student& s) {
                return s.id == request.studentId;
            });

        auto course = std::find_if(
            courses.begin(), courses.end(),
            [&](const Course& c) {
                return c.id == request.courseId;
            });

        if (student != students.end() &&
            course != courses.end() &&
            student->priority == request.priority) {

            status = RegistrationStatus::PENDING;
        }

    } catch (...) {
        status = RegistrationStatus::ERROR;
    }

    if (!writeFull(STDOUT_FILENO, &status, sizeof(status)))
        return 1;

    return status == RegistrationStatus::PENDING ? 0 : 1;
}
