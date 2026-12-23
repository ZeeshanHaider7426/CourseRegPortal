#include "fifo.hpp"
#include "paths.hpp"

#include <cerrno>
#include <cstdio>
#include <sys/stat.h>
#include <unistd.h>

bool createFifo(const std::string& path)
{
    if (mkdir(Paths::runtime, 0700) == -1 &&
        errno != EEXIST) {
        perror("mkdir");
        return false;
    }

    if (mkfifo(path.c_str(), 0600) == -1) {
        if (errno != EEXIST) {
            perror("mkfifo");
            return false;
        }

        struct stat info{};

        if (lstat(path.c_str(), &info) == -1 ||
            !S_ISFIFO(info.st_mode)) {
            std::fprintf(stderr, "Not a FIFO: %s\n",
                         path.c_str());
            return false;
        }
    }

    return true;
}
bool writeFull(int fd, const void* data,
               std::size_t size)
{
    const char* bytes = static_cast<const char*>(data);
    std::size_t sent = 0;

    while (sent < size) {
        ssize_t count = write(fd, bytes + sent,
                              size - sent);

        if (count == -1 && errno == EINTR)
            continue;

        if (count <= 0) {
            perror("write");
            return false;
        }

        sent += static_cast<std::size_t>(count);
    }

    return true;
}
bool readFull(int fd, void* data,
              std::size_t size)
{
    char* bytes = static_cast<char*>(data);
    std::size_t received = 0;

    while (received < size) {
        ssize_t count = read(fd, bytes + received,
                             size - received);

        if (count == -1 && errno == EINTR)
            continue;

        if (count == 0) {
            errno = EPIPE;
            return false;
        }

        if (count < 0) {
            perror("read");
            return false;
        }

        received += static_cast<std::size_t>(count);
    }

    return true;
}
bool removeFifo(const std::string& path)
{
    if (unlink(path.c_str()) == -1 &&
        errno != ENOENT) {
        perror("unlink");
        return false;
    }

    return true;
}
