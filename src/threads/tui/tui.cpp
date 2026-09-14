#include "tui.h"
#include <iostream>
#include <sstream>

std::string taskTypeName(TaskType t)
{
    switch (t)
    {
    case TaskType::SEARCH:
        return "SEARCH";
    case TaskType::HOLD:
        return "ON HOLD";
    case TaskType::GOTO:
        return "GOTO";
    case TaskType::ORBIT_TARGET:
        return "ORBIT_TARGET";
    }
    return "?";
}

void printTaskStatus(const Task &t)
{
    std::cout << "[task] type=" << taskTypeName(t.type)
              << " center=(" << t.center_north << "," << t.center_east << ")"
              << " radius=" << t.radius
              << " target_id=" << t.target_id
              << " goto=(" << t.goto_north << "," << t.goto_east << ")\n";
}

void commandThread(SharedState &state)
{
    std::cout << "Commands: search <radius> | goto <north> <east> | focus <id> | status \n";
    std::string line;

    while (state.running && std::getline(std::cin, line))
    {
        std::istringstream iss(line);
        std::string cmd;

        iss >> cmd;

        Task new_task;
        bool valid = true;

        if (cmd == "search")
        {
            float radius;

            if (iss >> radius)
            {
                new_task.type = TaskType::SEARCH;
                new_task.radius = radius;
            }
            else
            {
                std::cout << "Format: circle <radius>\n";
                valid = false;
            }
        }
        else if (cmd == "goto")
        {
            float n, e;

            if (iss >> n >> e)
            {
                new_task.type = TaskType::GOTO;
                new_task.goto_north = n;
                new_task.goto_east = e;
            }
            else
            {
                std::cout << "Format: goto <north> <east>\n";
                valid = false;
            }
        }
        else if (cmd == "focus")
        {
            int id;

            if (iss >> id)
            {
                new_task.type = TaskType::ORBIT_TARGET;
                new_task.target_id = id;
                new_task.radius = 8.0f;
            }

            else
            {
                std::cout << "ex: focus <id>\n";
                valid = false;
            }
        }
        else if (cmd == "status")
        {
            std::lock_guard<std::mutex> lock(state.task.mtx);

            printTaskStatus(state.task.current);
            valid = false;
        }
        else if (cmd == "exit")
        {
            state.running = false;
            valid = false;
        }
        else
        {
            std::cout << "Unknownn: " << cmd << "\n";
            valid = false;
        }

        if (valid)
        {
            {
                std::lock_guard<std::mutex> lock(state.task.mtx);
                new_task.center_north = state.task.current.center_north;
                new_task.center_east = state.task.current.center_east;
                state.task.current = new_task;
            }

            std::cout << "[task changed] ";

            printTaskStatus(new_task);
        }
    }
}