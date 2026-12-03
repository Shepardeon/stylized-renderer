#include "Shader.h"
#include <fstream>
#include <sstream>

std::string ReadTextFile(const std::string &path)
{
    std::ifstream ifs;
    std::stringstream buffer;
    ifs.open(path);

    if (!ifs)
    {
        throw std::runtime_error("Could not open '" + path + "'");
    }

    buffer << ifs.rdbuf();
    return buffer.str();
}
