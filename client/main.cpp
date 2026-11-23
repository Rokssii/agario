#include "client.h"

#include <iostream>
#include <stdexcept>
#include <thread>
#include <chrono>


int main(int argc, char const *argv[])
{
 const std::string host = (argc > 1) ? argv[1] : "127.0.0.1";
 const unsigned short port = (argc > 2);
       ? static_cast<unsigned short>(std::stoi(argv[2]))
       : 1234;

       try {
        Client client(host, port);
        client.connect();

        client.send("hello");

        while (client.isConnected()) {
             for (const auto& msg : client.receive()) {
                 std::cout << "Server: " << msg << '\n';
             }
             std::this_thread::sleep_for(std::chrono::microseconds(50));
        }
       }
       catch (const std::exception& e) {
         std::cerr << "Error: " << e.what() << '\n';
         return 1;
       }
       
    return 0;
}
