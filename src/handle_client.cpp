#include "../include/server.h"
#include "../include/handle_client.h"
#include "../include/resp_parser.h"
#include "../include/command_handler.h"
#include <sys/socket.h>
#include <sys/time.h>
#include <iostream>
#include <unistd.h>

void handle_client(int client_socket)
{
    struct timeval tv;
    tv.tv_sec = 10;
    tv.tv_usec = 0;
    setsockopt(client_socket, SOL_SOCKET, SO_RCVTIMEO, (const char *)&tv, sizeof tv);

    std::string client_buffer = "";

    while (true)
    {
        char buffer[4096] = {0};
        int bytes_recv = recv(client_socket, buffer, sizeof(buffer), 0);

        if (bytes_recv <= 0)
        {
            std::cout << "Client_fd-" << client_socket << " ~ disconnected or timeout\n";
            break;
        }

        client_buffer.append(buffer, bytes_recv);
        std::vector<std::string> cmd = parse_resp(client_buffer);

        if (cmd.empty())
        {
            if (client_buffer.size() > 10000)
            {
                client_buffer.clear();
            }
            continue;
        }

        std::string response = handle_cmd(cmd, true);
        send(client_socket, response.c_str(), response.size(), 0);

        client_buffer.clear();
    }
    close(client_socket);
}