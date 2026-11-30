#include "client.h"
#include "protocol.h"

#include <iostream>
#include <string>
#include <thread>
#include <chrono>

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
        Client client(host, tcpPort, udpPort);
        client.connect();

        client.sendJoin("Player");
        uint32_t myld = 0;
        bool registered = false;

        while (client.isConnected()) {
             for (const auto& msg : client.receive()) {
              switch (msg.type) {
                case protocol::MSG_WELCOME: {
                  protocol::WelcomeMsg w;
                  if (protocol::parse_welcome(msg.payload, w)) {
                    myld = w.id;
                    std::cout << "Welcome, ваш id: " << myld << '\n';
                  }
                  break;
                }
                case protocol::MSG_DIED:
                  std::cout << "Вас съели!\n";
                  break;
                  default:
                  break;
              }
             }
             if (myld != 0 && !registered) {
              client.sendUdpHello(myld);
              registered = true;
              std::cout << "UDP  зарегистрирован\n";
             }

             for (const auto& msg : client.receiveUdp()) {
              if (msg.type == protocol::MSG_STATE) {
                protocol::StateMsg s;
                if (protocol::parse_state(msg.payload, s)) {
                std::cout << "Игроков: " << s.players.size()
                  << " , еды: " << s.food.size() << '\n';
                }
              }
             }

             std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
       }
       catch (const std::exception& e) {
         std::cerr << "Error: " << e.what() << '\n';
         return 1;
       }
       
    return 0;
}
