#pragma once

#include <string>
#include <vector>
#include "RobotBase.h"


struct RobotData
{
    RobotBase* robot;
    void* library;
    bool alive;
};

class Arena
{
private:
    int m_rows;
    int m_cols;
    std::vector<std::vector<char>> m_board;
    std::vector<RobotData> m_robots;

    bool in_bounds(int row, int col) const;
    bool place_obstacle(char type);

    std::vector<RadarObj> scan_radar(int row, int col, int direction) const;
    bool process_shot(RobotData& shooter, int shot_row, int shot_col);
    void process_movement(RobotData& data);
    bool check_winner() const;

public:
    Arena(int rows, int cols);
    ~Arena();
    
    void place_obstacles(int flamethrowers, int pits, int mounds);
    void load_robots();
    void place_robots();
    void display() const;
    void run_game();


};
