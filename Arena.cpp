#include "Arena.h"

#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <dlfcn.h>
#include <filesystem>
#include <algorithm>
#include <thread>
#include <chrono>

Arena::Arena(int rows, int cols)
    : m_rows(rows), m_cols(cols)
{
    if (rows <= 0 || cols <= 0)
    {
        throw std::invalid_argument("Arena dimensions must be positive.");
    }

    m_board.resize(static_cast<std::size_t>(rows),
                   std::vector<char>(static_cast<std::size_t>(cols), '.'));
}

bool Arena::in_bounds(int row, int col) const
{
    return row >= 0 && row < m_rows && col >= 0 && col < m_cols;
}

bool Arena::place_obstacle(char type)
{
    // Try a bounded number of random locations so a full board cannot loop forever.
    const int max_attempts = m_rows * m_cols * 2;
    for (int attempt = 0; attempt < max_attempts; ++attempt)
    {
        const int row = std::rand() % m_rows;
        const int col = std::rand() % m_cols;

        if (m_board[static_cast<std::size_t>(row)][static_cast<std::size_t>(col)] == '.')
        {
            m_board[static_cast<std::size_t>(row)][static_cast<std::size_t>(col)] = type;
            return true;
        }
    }
    return false;
}

void Arena::place_obstacles(int flamethrowers, int pits, int mounds)
{
    for (int i = 0; i < flamethrowers; ++i)
    {
        if (!place_obstacle('F'))
            break;
    }
    for (int i = 0; i < pits; ++i)
    {
        if (!place_obstacle('P'))
            break;
    }
    for (int i = 0; i < mounds; ++i)
    {
        if (!place_obstacle('M'))
            break;
    }
}

void Arena::load_robots()
{
    // Compile all robot source files.
    for (const auto& entry : std::filesystem::directory_iterator("."))
    {
        if (!entry.is_regular_file())
        {
            continue;
        }

        std::string filename = entry.path().filename().string();

        if (filename.rfind("Robot_", 0) != 0 ||
            entry.path().extension() != ".cpp")
        {
            continue;
        }

        std::string library_name =
            entry.path().stem().string() + ".so";

        // Only allow ordinary filename characters in the command.
        if (filename.find_first_not_of(
            "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
            "abcdefghijklmnopqrstuvwxyz"
            "0123456789_.-") != std::string::npos)
        {
            std::cerr << "Invalid robot filename: "
                      << filename << '\n';
            continue;
        }

        std::string command =
            "g++ -std=c++20 -fPIC -shared \"./" + filename +
            "\" RobotBase.cpp -o \"./" + library_name + "\"";

        std::cout << "Compiling " << filename << "...\n";

        if (std::system(command.c_str()) != 0)
        {
            throw std::runtime_error(
                "Failed to compile " + filename);
        }
    }

    // Load all compiled robot libraries.
    for (const auto& entry : std::filesystem::directory_iterator("."))
    {
        if (!entry.is_regular_file())
            continue;

        const std::string filename = entry.path().filename().string();

        if (filename.size() < 9 ||
            filename.compare(0, 6, "Robot_") != 0 ||
            filename.compare(filename.size() - 3, 3, ".so") != 0)
        {
            continue;
        }

        const std::string library_path = "./" + filename;
        void* library = dlopen(library_path.c_str(), RTLD_NOW);

        if (!library)
        {
            std::cerr << "Could not load " << filename
                      << ": " << dlerror() << '\n';
            continue;
        }

        dlerror();

        RobotFactory factory =
            reinterpret_cast<RobotFactory>(
                dlsym(library, "create_robot"));

        const char* error = dlerror();

        if (error)
        {
            std::cerr << "Could not find create_robot in "
                      << filename << ": " << error << '\n';
            dlclose(library);
            continue;
        }

        if (!factory)
        {
            std::cerr << "Invalid robot factory in "
                      << filename << '\n';
            dlclose(library);
            continue;
        }

        RobotBase* robot = factory();

        if (!robot)
        {
            std::cerr << "Failed to create robot from "
                      << filename << '\n';
            dlclose(library);
            continue;
        }

        robot->set_boundaries(m_rows - 1, m_cols - 1);

        robot->m_name = filename;

        const std::string symbols =
            "ABCDEGHIJKLNOQSTUVWYZ0123456789";

        robot->m_character =
            symbols[m_robots.size() % symbols.size()];

        m_robots.push_back({robot, library, true});

        std::cout << "Loaded robot: " << filename << '\n';
    }

    std::cout << "Total robots loaded: "
              << m_robots.size() << '\n';
}

void Arena::place_robots()
{
    std::vector<std::pair<int, int>> occupied;

    for (RobotData& data : m_robots)
    {
        bool placed = false;

        for (int attempt = 0; attempt < m_rows * m_cols * 2; ++attempt)
        {
            int row = std::rand() % m_rows;
            int col = std::rand() % m_cols;

            if (m_board[row][col] != '.')
            {
                continue;
            }

            std::pair<int, int> position = {row, col};

            if (std::find(occupied.begin(), occupied.end(),
                          position) != occupied.end())
            {
                continue;
            }

            data.robot->move_to(row, col);
            occupied.push_back(position);

            placed = true;
            break;
        }

        if (!placed)
        {
            std::cerr << "Could not find a starting position for "
                      << data.robot->m_name << '\n';

            data.alive = false;
            data.robot->move_to(-1, -1);
        }
    }
}

void Arena::display() const
{
    std::cout << "    ";

    for (int col = 0; col < m_cols; ++col)
        std::cout << (col % 10) << ' ';

    std::cout << '\n';

    for (int row = 0; row < m_rows; ++row)
    {
        std::cout.width(3);
        std::cout << row << ' ';

        for (int col = 0; col < m_cols; ++col)
        {
            char cell = m_board[static_cast<std::size_t>(row)]
                               [static_cast<std::size_t>(col)];

            for (const RobotData& data : m_robots)
            {
                int robot_row, robot_col;
                data.robot->get_current_location(robot_row, robot_col);

                if (robot_row == row && robot_col == col)
                {
                    cell = data.alive ? data.robot->m_character : 'X';
                    break;
                }
            }

            std::cout << cell << ' ';
        }

        std::cout << '\n';
    }
    std::cout << "\nLegend:\n"
        << ". = Empty space\n"
        << "M = Mound\n"
        << "F = Flamethrower\n"
        << "P = Pit\n"
        << "X = Destroyed robot\n\n";
}

std::vector<RadarObj> Arena::scan_radar(int row, int col, int direction) const
{
    std::vector<RadarObj> results;

    if (direction < 1 || direction > 8)
    {
        return results;
    }

    int row_change = directions[direction].first;
    int col_change = directions[direction].second;

    row += row_change;
    col += col_change;

    while (in_bounds(row, col))
    {
        char cell = m_board[row][col];

        // Check for obstacles.
        if (cell == 'M' || cell == 'F' || cell == 'P')
        {
            results.push_back(RadarObj(cell, row, col));
        }

        // Check for robots.
        for (const RobotData& data : m_robots)
        {
            int robot_row;
            int robot_col;

            data.robot->get_current_location(robot_row, robot_col);

            if (robot_row == row && robot_col == col)
            {
                char type = data.alive ? 'R' : 'X';

                results.push_back(RadarObj(type, row, col));
            }
        }

        row += row_change;
        col += col_change;
    }

    return results;
}

bool Arena::process_shot(RobotData& shooter, int shot_row, int shot_col)
{
    RobotBase* robot = shooter.robot;

    int row;
    int col;

    robot->get_current_location(row, col);

    WeaponType weapon = robot->get_weapon();

    if (!in_bounds(shot_row, shot_col))
    {
        return false;
    }

    int row_diff = shot_row - row;
    int col_diff = shot_col - col;

    int row_dir = (row_diff > 0) - (row_diff < 0);
    int col_dir = (col_diff > 0) - (col_diff < 0);

    int damage = 0;
    bool hit = false;

    if (weapon == grenade)
    {
        if (robot->get_grenades() <= 0)
        {
            return false;
        }

        robot->decrement_grenades();
    }

    for (RobotData& target : m_robots)
    {
        if (!target.alive || target.robot == robot)
        {
            continue;
        }

        int target_row;
        int target_col;

        target.robot->get_current_location(target_row, target_col);

        bool target_hit = false;

        switch (weapon)
        {
            case hammer:
                damage = 20;

                if (std::abs(row_diff) <= 1 &&
                    std::abs(col_diff) <= 1)
                {
                    target_hit = target_row == shot_row &&
                                 target_col == shot_col;
                }
                break;

            case grenade:
                damage = 30;

                target_hit =
                    std::abs(target_row - shot_row) <= 1 &&
                    std::abs(target_col - shot_col) <= 1;
                break;

            case railgun:
                damage = 25;

                if (row_dir != 0 || col_dir != 0)
                {
                    int r = row + row_dir;
                    int c = col + col_dir;

                    while (in_bounds(r, c))
                    {
                        if (target_row == r && target_col == c)
                        {
                            target_hit = true;
                            break;
                        }

                        r += row_dir;
                        c += col_dir;
                    }
                }
                break;

            case flamethrower:
                damage = 15;

                if (row_dir == 0 && col_dir == 0)
                {
                    break;
                }

                for (int distance = 1; distance <= 4; ++distance)
                {
                    int r = row + row_dir * distance;
                    int c = col + col_dir * distance;

                    for (int width = -1; width <= 1; ++width)
                    {
                        int flame_row = r + col_dir * width;
                        int flame_col = c - row_dir * width;

                        if (target_row == flame_row &&
                            target_col == flame_col)
                        {
                            target_hit = true;
                        }
                    }
                }
                break;
        }

        if (target_hit)
        {
            int actual_damage =
                std::max(0, damage - target.robot->get_armor());

            int health = target.robot->take_damage(actual_damage);

            target.robot->reduce_armor(1);

            hit = true;

            std::cout << robot->m_name << " hit "
                      << target.robot->m_name << " for "
                      << actual_damage << " damage.\n";

            if (health <= 0)
            {
                target.alive = false;

                std::cout << target.robot->m_name
                          << " was destroyed!\n";
            }
        }
    }

    return hit;
}

void Arena::process_movement(RobotData& data)
{
    RobotBase* robot = data.robot;

    int direction = 0;
    int distance = 0;

    robot->get_move_direction(direction, distance);

    if (direction < 1 || direction > 8 || distance <= 0)
    {
        return;
    }

    distance = std::min(distance, robot->get_move_speed());

    int row;
    int col;

    robot->get_current_location(row, col);

    int row_change = directions[direction].first;
    int col_change = directions[direction].second;

    for (int step = 0; step < distance; ++step)
    {
        int new_row = row + row_change;
        int new_col = col + col_change;

        // Stop at the arena boundary.
        if (!in_bounds(new_row, new_col))
        {
            break;
        }

        char cell = m_board[new_row][new_col];

        // Mounds block movement.
        if (cell == 'M')
        {
            break;
        }

        // Check for collisions with other robots.
        bool blocked = false;

        for (const RobotData& other : m_robots)
        {
            if (other.robot == robot)
            {
                continue;
            }

            int other_row;
            int other_col;

            other.robot->get_current_location(other_row, other_col);

            if (other_row == new_row && other_col == new_col)
            {
                blocked = true;
                break;
            }
        }

        if (blocked)
        {
            break;
        }

        // Move the robot one cell.
        robot->move_to(new_row, new_col);

        std::cout << robot->m_name << " moved to ("
                    << new_row << ", " << new_col << ").\n";

        row = new_row;
        col = new_col;

        // Pits permanently disable movement.
        if (cell == 'P')
        {
            robot->disable_movement();

            std::cout << robot->m_name
                      << " fell into a pit!\n";

            break;
        }

        // Flamethrower obstacles cause damage.
        if (cell == 'F')
        {
            int damage = std::max(0, 15 - robot->get_armor());

            int health = robot->take_damage(damage);

            robot->reduce_armor(1);

            std::cout << robot->m_name
                      << " took " << damage
                      << " damage from a flamethrower!\n";

            if (health <= 0)
            {
                data.alive = false;

                std::cout << robot->m_name
                          << " was destroyed!\n";

                break;
            }
        }
    }
}

bool Arena::check_winner() const
{
    int alive_count = 0;

    for (const RobotData& data : m_robots)
    {
        if (data.alive)
        {
            ++alive_count;
        }
    }

    return alive_count <= 1;
}

void Arena::run_game()
{
    int round = 0;
    const int max_rounds = 1000;

    while (!check_winner() && round < max_rounds)
    {
        ++round;

        std::cout << "\033[2J\033[H";

        std::cout << "\n========== Round "
                << round << " ==========\n";

        for (RobotData& data : m_robots)
        {
            // Skip dead robots.
            if (!data.alive)
            {
                continue;
            }

            RobotBase* robot = data.robot;

            std::cout << "\n[" << robot->m_character << "] "
                    << robot->m_name << " begins turn.\n";

            // Get the radar direction.
            int radar_direction = 0;

            robot->get_radar_direction(radar_direction);

            // Get the robot's current location.
            int row;
            int col;

            robot->get_current_location(row, col);

            // Perform the radar scan.
            std::vector<RadarObj> radar_results =
                scan_radar(row, col, radar_direction);

            // Give the radar results to the robot.
            robot->process_radar_results(radar_results);

            std::cout << "Radar detected "
                    << radar_results.size() << " object(s).\n";

            // Ask the robot whether it wants to shoot.
            int shot_row = 0;
            int shot_col = 0;

            bool wants_to_shoot =
                robot->get_shot_location(shot_row, shot_col);

            bool can_shoot =
                robot->get_weapon() != grenade ||
                robot->get_grenades() > 0;

            if (wants_to_shoot && can_shoot)
            {
                std::cout << "Shooting at (" << shot_row
                        << ", " << shot_col << ").\n";

                if (!process_shot(data, shot_row, shot_col))
                {
                    std::cout << "No robots hit.\n";
                }
            }
            else
            {
                process_movement(data);
            }

            // Check whether the game is over.
            if (check_winner())
            {
                break;
            }
        }

        display();

        for (const RobotData& data : m_robots)
        {
            std::cout << '[' << data.robot->m_character << "] "
                    << data.robot->print_stats() << '\n';
        }

        std::cout << std::flush;

        std::this_thread::sleep_for(
            std::chrono::milliseconds(1500));
    }

    std::cout << "\n========== Game Over ==========\n";

    if (!check_winner())
    {
        std::cout << "Draw! Maximum rounds reached.\n";
        return;
    }

    for (const RobotData& data : m_robots)
    {
        if (data.alive)
        {
            std::cout << "Winner: "
                      << data.robot->m_name << '\n';

            return;
        }
    }

    std::cout << "No surviving robots. Draw!\n";
}

Arena::~Arena()
{
    for (RobotData& data : m_robots)
    {
        delete data.robot;

        if (data.library)
            dlclose(data.library);
    }
}
