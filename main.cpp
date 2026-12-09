#include "Arena.h"

#include <cstdlib>
#include <ctime>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

struct ArenaConfig
{
    int rows = 20;
    int cols = 20;
    int flamethrowers = 5;
    int pits = 5;
    int mounds = 5;
};

bool load_config(const std::string& filename, ArenaConfig& config)
{
    std::ifstream input(filename);
    if (!input)
    {
        std::cerr << "Could not open config file: " << filename << '\n';
        return false;
    }

    std::string line;
    while (std::getline(input, line))
    {
        const std::size_t colon = line.find(':');
        if (colon == std::string::npos)
            continue;

        const std::string key = line.substr(0, colon);
        std::istringstream value(line.substr(colon + 1));

        if (key == "Arena_Size")
            value >> config.rows >> config.cols;
        else if (key == "Flamethrowers")
            value >> config.flamethrowers;
        else if (key == "Pits")
            value >> config.pits;
        else if (key == "Mounds")
            value >> config.mounds;
    }

    if (config.rows < 1 || config.cols < 1 || config.rows > 100 || config.cols > 100 ||
        config.flamethrowers < 0 || config.pits < 0 || config.mounds < 0)
    {
        std::cerr << "Invalid arena dimensions or obstacle count in config file.\n";
        return false;
    }
    return true;
}

int main(int argc, char* argv[])
{
    if (argc != 2)
    {
        std::cerr << "Usage: ./RobotWarz config.txt\n";
        return 1;
    }

    ArenaConfig config;
    if (!load_config(argv[1], config))
        return 1;

    std::srand(static_cast<unsigned int>(std::time(nullptr)));

    Arena arena(config.rows, config.cols);
    arena.place_obstacles(config.flamethrowers, config.pits, config.mounds);
    arena.load_robots();
    arena.place_robots();

    std::cout << "========== RobotWarz Arena Setup ==========\n";
    arena.display();
    arena.run_game();
    return 0;
}
