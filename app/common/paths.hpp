#ifndef PATHS_HPP
#define PATHS_HPP

namespace Paths {

constexpr const char* runtime = "/tmp/regportal";

constexpr const char* registrationFifo =
    "/tmp/regportal/registration_request.fifo";

constexpr const char* allocationFifo =
    "/tmp/regportal/allocation_result.fifo";

constexpr const char* clashFifo =
    "/tmp/regportal/clash_result.fifo";

constexpr const char* logFile = "logs/regportal.log";

}

#endif
