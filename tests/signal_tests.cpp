#include "pages.h"

#include <csignal>
#include <iostream>

int main()
{
    if (!InstallTerminationSignalHandlers())
    {
        std::cerr << "Failed to install signal handlers\n";
        return 1;
    }

    if (std::raise(SIGTERM) != 0)
    {
        ShutdownTerminationSignalHandlers();
        std::cerr << "Failed to raise SIGTERM\n";
        return 1;
    }

    const int consumedSignal = ConsumeTerminationSignal();
    const int recordedSignal = TerminationSignal();
    ShutdownTerminationSignalHandlers();

    if (consumedSignal != SIGTERM || recordedSignal != SIGTERM)
    {
        std::cerr << "Termination signal was not delivered through the self-pipe\n";
        return 1;
    }

    return 0;
}
