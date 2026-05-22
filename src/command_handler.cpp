#include "../include/command_handler.h"
#include "../include/database.h"
#include "../include/persistence.h"
#include "../include/resp_parser.h"
#include "../include/lru_cache.h"
#include <string>
#include <sstream>
#include <iostream>
#include <vector>

std::string handle_cmd(const std::vector<std::string> &cmd, const bool &should_persist)
{

    if (cmd.empty())
        return "-ERR bad request\r\n";

    if (cmd[0] == "SET")
    {
        if (cmd.size() < 3)
            return "-ERR wrong args\r\n";

        set_key(cmd[1], cmd[2]);
        lru_put(cmd[1]);
        if (should_persist)
        {
            write_file(cmd);
        }
        return "+OK\r\n";
    }
    else if (cmd[0] == "GET")
    {
        if (cmd.size() < 2)
            return "-ERR wrong args\r\n";

        std::string key = cmd[1];

        std::string value = get_key(key);

        if (value.empty())
            return "$-1\r\n";

        lru_get(key);

        return "$" + std::to_string(value.size()) + "\r\n" + value + "\r\n";
    }
    else if (cmd[0] == "DEL")
    {
        if (cmd.size() < 2)
            return "-ERR wrong args\r\n";
        if (del_key(cmd[1]))
        {
            lru_remove(cmd[1]);
            if (should_persist)
            {
                write_file(cmd);
            }
            return "+OK\r\n";
        }
        else
        {
            return ":0\r\n";
        }
    }
    else if (cmd[0] == "EXPIRE")
    {
        if (cmd.size() < 3)
            return "-ERR wrong args\r\n";

        int ttl;

        try
        {
            ttl = std::stoi(cmd[2]);
        }
        catch (...)
        {
            return "-ERR invalid integer\r\n";
        }

        if (set_expiry(cmd[1], ttl))
        {
            if (should_persist)
            {
                write_file(cmd);
            }
            return "+OK\r\n";
        }
        else
        {
            return ":0\r\n";
        }
    }
    return "-ERR unknown command\r\n";
}