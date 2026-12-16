#include "Net.h"

#ifdef _WIN32
  #define WIN32_LEAN_AND_MEAN
  #include <winsock2.h>
  #include <ws2tcpip.h>
  using socklen_t = int;
  #define DFZ_CLOSE closesocket
#else
  #include <arpa/inet.h>
  #include <fcntl.h>
  #include <netinet/in.h>
  #include <sys/socket.h>
  #include <unistd.h>
  #define DFZ_CLOSE close
#endif

namespace dfz
{
namespace
{
    void ensureStarted()
    {
#ifdef _WIN32
        static bool started = []
        {
            WSADATA data;
            return WSAStartup (MAKEWORD (2, 2), &data) == 0;
        }();
        (void) started;
#endif
    }

    sockaddr_in localAddress (int port)
    {
        sockaddr_in addr {};
        addr.sin_family = AF_INET;
        addr.sin_port = htons ((uint16_t) port);
        addr.sin_addr.s_addr = htonl (INADDR_LOOPBACK);
        return addr;
    }
}

UdpReceiver::UdpReceiver() { ensureStarted(); }

UdpReceiver::~UdpReceiver()
{
    if (sock >= 0)
        DFZ_CLOSE ((decltype (socket (0, 0, 0))) sock);
}

bool UdpReceiver::open (int port)
{
    auto s = socket (AF_INET, SOCK_DGRAM, IPPROTO_UDP);

    if ((intptr_t) s < 0)
        return false;

    // Many tracks at 90 frames a second: give the socket room.
    int bufferSize = 4 * 1024 * 1024;
    setsockopt (s, SOL_SOCKET, SO_RCVBUF, (const char*) &bufferSize, sizeof (bufferSize));

    auto addr = localAddress (port);

    if (bind (s, (sockaddr*) &addr, sizeof (addr)) != 0)
    {
        DFZ_CLOSE (s);
        return false;
    }

#ifdef _WIN32
    u_long nonBlocking = 1;
    ioctlsocket (s, FIONBIO, &nonBlocking);
#else
    fcntl (s, F_SETFL, fcntl (s, F_GETFL, 0) | O_NONBLOCK);
#endif

    sock = (intptr_t) s;
    return true;
}

size_t UdpReceiver::read (uint8_t* buffer, size_t capacity)
{
    if (sock < 0)
        return 0;

    const auto got = recv ((decltype (socket (0, 0, 0))) sock, (char*) buffer, (int) capacity, 0);
    return got > 0 ? (size_t) got : 0;
}

void UdpReceiver::sendLocal (int port, const uint8_t* data, size_t size)
{
    ensureStarted();
    static auto s = socket (AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    auto addr = localAddress (port);
    sendto (s, (const char*) data, (int) size, 0, (sockaddr*) &addr, sizeof (addr));
}
} // namespace dfz
