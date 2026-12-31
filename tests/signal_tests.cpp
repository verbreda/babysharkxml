#include "pages.h"

#include <csignal>
#include <iostream>

namespace
{
bool Check(bool condition, const char *message)
{
    if (!condition)
    {
        std::cerr << "FAIL: " << message << '\n';
        return false;
    }
    return true;
}
} // namespace

int main()
{
    bool ok = true;

    ok &= Check(ConsumeTerminationSignal() == 0 && TerminationSignal() == 0,
        "signal state was not initially clear");

    // Installation is idempotent; repeated installs must not leak descriptors
    // or clobber the active handlers.
    ok &= Check(InstallTerminationSignalHandlers(),
        "initial signal handler installation failed");
    ok &= Check(InstallTerminationSignalHandlers(),
        "repeated signal handler installation failed");

    const int signals[] = {SIGTERM, SIGHUP, SIGINT};
    for (int sig: signals)
    {
        ok &= Check(std::raise(sig) == 0, "failed to raise signal");
        const int consumed = ConsumeTerminationSignal();
        ok &= Check(consumed == sig && TerminationSignal() == sig,
            "signal was not delivered through the self-pipe");
    }

    // Multiple signals arriving before the loop drains the pipe must collapse
    // to the last signal without leaving the handler in a bad state.
    ok &= Check(std::raise(SIGINT) == 0 && std::raise(SIGTERM) == 0,
        "failed to raise back-to-back signals");
    ok &= Check(ConsumeTerminationSignal() == SIGTERM &&
            TerminationSignal() == SIGTERM,
        "back-to-back signals did not record the last signal");

    ShutdownTerminationSignalHandlers();
    ShutdownTerminationSignalHandlers();

    // Handlers can be reinstalled after shutdown.
    ok &= Check(InstallTerminationSignalHandlers(),
        "signal handler reinstallation failed");
    ok &= Check(std::raise(SIGHUP) == 0 && ConsumeTerminationSignal() == SIGHUP,
        "reinstalled SIGHUP handler did not fire");
    ShutdownTerminationSignalHandlers();

    if (!ok)
    {
        ShutdownTerminationSignalHandlers();
        return 1;
    }
    std::cout << "Signal shutdown tests passed\n";
    return 0;
}
