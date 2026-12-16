#pragma once
// Non-blocking UDP receiver on 127.0.0.1 (Windows and Linux).

#include <cstddef>
#include <cstdint>

namespace dfz
{
class UdpReceiver
{
public:
    UdpReceiver();
    ~UdpReceiver();

    /** Returns false if the port is taken (e.g. the overlay is already running). */
    bool open (int port);

    /** Returns the number of bytes read, or 0 if nothing is waiting. */
    size_t read (uint8_t* buffer, size_t capacity);

    /** Sends to 127.0.0.1:port (demo mode uses this so it takes the real path). */
    static void sendLocal (int port, const uint8_t* data, size_t size);

private:
    intptr_t sock = -1;
};
} // namespace dfz
