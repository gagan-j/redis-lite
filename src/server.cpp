#include "../include/server.h"
#include "../include/command_handler.h"
#include "../include/persistence.h"
#include "../include/database.h"
#include "../include/resp_parser.h"
#include "../include/thread_pool.h"
#include "../include/lru_cache.h"
#include <iostream>
#include <cstring>
#include <sys/socket.h>
#include <netinet/in.h>
#include <thread>

void Server::start(int port)
{
    int server_fd = socket(AF_INET, SOCK_STREAM, 0);

    if (server_fd < 0)
    {
        std::cout << "Socket creation failed\n";
        return;
    }
    std::cout << "Socket created\n";

    sockaddr_in server_address;

    server_address.sin_family = AF_INET;
    server_address.sin_addr.s_addr = INADDR_ANY;
    server_address.sin_port = htons(port);

    if (bind(server_fd, (sockaddr *)&server_address, sizeof(server_address)) < 0)
    {
        std::cout << "Bind failed\n";
        return;
    }

    std::cout << "Bind successful\n";

    if (listen(server_fd, 5) < 0)
    {
        std::cout << "Listen failed\n";
        return;
    }
    std::cout << "Server listening on port " << port << "\n";
    read_file();
    lru_set_capacity(3);
    std::thread cleaner(cleanup_expired_keys);
    cleaner.detach();

    ThreadPool pool(4);

    while (true)
    {

        int client_socket = accept(server_fd, nullptr, nullptr);

        if (client_socket < 0)
        {
            std::cout << "Accepted failed\n";
            return;
        }

        std::cout << "Client_fd-" << client_socket << " ~ connected\n";

        pool.enqueue(client_socket);
    }
}
