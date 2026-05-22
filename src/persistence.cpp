#include <iostream>
#include <fstream>
#include <string>
#include "../include/command_handler.h"
#include <sstream>
#include <vector>
#include <mutex>

std::mutex aof_mutex;
void write_file(const std::vector<std::string> &cmd)
{
    std::lock_guard<std::mutex> lock(aof_mutex);
    std::ofstream file("appendonly.aof", std::ios::app);

    std::string line = "";

    for (int i = 0; i < cmd.size(); i++)
    {
        line += cmd[i];
        if (i != cmd.size() - 1)
        {
            line += " ";
        }
    }
    if (file.is_open())
    {

        file << line << "\n";
        file.flush();
    }
}
void read_file()
{
    std::ifstream file("appendonly.aof");
    if (file.is_open())
    {
        std::string cur_line;
        while (getline(file, cur_line))
        {
            std::stringstream ss(cur_line);
            std::string token;
            std::vector<std::string> cmd;
            while (ss >> token)
            {
                cmd.push_back(token);
            }
            handle_cmd(cmd, false);
        }
    }
}
