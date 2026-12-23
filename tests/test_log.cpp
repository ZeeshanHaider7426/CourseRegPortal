// Simple test for the shared logging helper (app/common/log.hpp)
#include "log.hpp"

int main()
{
    writeLog("TEST", "logger started");
    writeLog("PORTAL", "registration request received");
    writeLog("ALLOCATOR", "seat allocated");
    writeLog("CHECKER", "no timetable clash found");
    return 0;
}
