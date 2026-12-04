#include "app.h"

#include <iostream>
#include <string>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

int main(int argc, char const* argv[])
{
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif

    const std::string host = (argc > 1) ? argv[1] : "127.0.0.1";
    const unsigned short tcpPort = (argc > 2)
        ? static_cast<unsigned short>(std::stoi(argv[2]))
        : 9002;
    const unsigned short udpPort = (argc > 3)
        ? static_cast<unsigned short>(std::stoi(argv[3]))
        : 9003;

    try {
        const std::string name = (argc > 4) ? argv[4] : "Player";
    App app(host, tcpPort, udpPort, name);
        app.run();
    }
    catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << '\n';
        return 1;
    }

    return 0;
}
