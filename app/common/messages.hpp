#ifndef MESSAGES_HPP
#define MESSAGES_HPP

#include <cstdint>

// Shared message types for the registration pipeline.

enum class RegistrationStatus : int32_t {
    PENDING = 0,
    ALLOCATED = 1,
    WAITLISTED = 2,
    CONFLICT = 3,
    REGISTERED = 4,
    ERROR = 5
};

// Portal -> Seat Allocator
struct RegistrationRequest {
    int32_t studentId;
    int32_t courseId;
    int32_t priority;
    int64_t timestamp;
};

// Seat Allocator -> Clash Checker
struct AllocationResult {
    RegistrationRequest request;
    int32_t day;
    int32_t startMinute;
    int32_t endMinute;
    RegistrationStatus status;
};

// Clash Checker -> Portal
struct ClashResult {
    int32_t studentId;
    int32_t courseId;
    int32_t conflictingCourseId;
    int32_t day;
    int32_t startMinute;
    int32_t endMinute;
    RegistrationStatus status;
};

#endif
