#ifndef FIFO_HPP
#define FIFO_HPP

#include <cstddef>
#include <string>

// Create the runtime directory and a named FIFO.
bool createFifo(const std::string& path);

// Transfer exactly the requested number of bytes.
bool writeFull(int fd, const void* data, std::size_t size);
bool readFull(int fd, void* data, std::size_t size);

// Remove a named FIFO.
bool removeFifo(const std::string& path);

#endif
