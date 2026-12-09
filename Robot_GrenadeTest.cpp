#include "RobotBase.h"
#include <cstdlib>

class GrenadeTest : public RobotBase
{
private:
    int m_target_row = -1;
    int m_target_col = -1;
    int m_radar_direction = 0;

public:
    GrenadeTest() : RobotBase(3, 4, grenade)
    {
    }

    void get_radar_direction(int& radar_direction) override
    {
        m_radar_direction = (m_radar_direction % 8) + 1;
        radar_direction = m_radar_direction;
    }

    void process_radar_results(
        const std::vector<RadarObj>& radar_results) override
    {
        m_target_row = -1;
        m_target_col = -1;

        for (const RadarObj& obj : radar_results)
        {
            if (obj.m_type == 'R')
            {
                m_target_row = obj.m_row;
                m_target_col = obj.m_col;
                break;
            }
        }
    }

    bool get_shot_location(int& shot_row, int& shot_col) override
    {
        if (m_target_row == -1 || get_grenades() <= 0)
        {
            return false;
        }

        shot_row = m_target_row;
        shot_col = m_target_col;

        return true;
    }

    void get_move_direction(int& direction, int& distance) override
    {
        direction = (std::rand() % 8) + 1;
        distance = 2;
    }
};

extern "C" RobotBase* create_robot()
{
    return new GrenadeTest();
}