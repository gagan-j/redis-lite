#include <string>
#include <vector>
#include <cctype>

std::vector<std::string> parse_resp(const std::string &input)
{
    std::vector<std::string> output;

    try
    {

        if (input.empty() || input[0] != '*')
        {
            return output;
        }

        size_t pos = 0;
        size_t end = input.find("\r\n", pos);

        if (end == std::string::npos)
            return output;

        std::string first_line = input.substr(pos + 1, end - pos - 1);
        pos = end + 2;
        int arrsize = std::stoi(first_line);

        for (int i = 0; i < arrsize; i++)
        {
            end = input.find("\r\n", pos);

            if (end == std::string::npos)
                return output;

            std::string line = input.substr(pos + 1, end - pos - 1);
            pos = end + 2;
            int len = std::stoi(line);

            output.push_back(input.substr(pos, len));

            pos = pos + len + 2;
        }
        if (!output.empty())
        {
            for (char &c : output[0])
            {
                c = std::toupper(static_cast<unsigned char>(c));
            }
        }
    }
    catch (...)
    {
        return {};
    }

    return output;
}