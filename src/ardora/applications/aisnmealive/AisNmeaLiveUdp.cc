#include "inet/features.h"

#ifdef INET_WITH_NETWORKEMULATIONSUPPORT

#include <type_traits>
#include <unistd.h>

#include "inet/emulation/transportlayer/udp/ExtLowerUdp.h"

namespace inet {

// INET 4.8.0 unregisters the scheduler callback and deletes its Socket,
// but the Socket has no destructor to close the Linux descriptor.
class AisNmeaLiveUdp : public ExtLowerUdp
{
  protected:
    virtual void close(int socketId) override
    {
        static_assert(std::is_trivially_destructible_v<Socket>,
                "Recheck descriptor ownership before using this adapter with a newer INET");
        auto it = socketIdToSocketMap.find(socketId);
        int fd = it == socketIdToSocketMap.end() ? -1 : it->second->fd;
        ExtLowerUdp::close(socketId);
        if (fd >= 0)
            ::close(fd);
    }

  public:
    virtual ~AisNmeaLiveUdp()
    {
        // A run can end before the scheduled stop. Each close erases its entry.
        while (!socketIdToSocketMap.empty())
            close(socketIdToSocketMap.begin()->first);
    }
};

Define_Module(AisNmeaLiveUdp);

} // namespace inet

#endif // INET_WITH_NETWORKEMULATIONSUPPORT
