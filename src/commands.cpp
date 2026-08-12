#include "commands.h"
#include "task.h"
#include <iostream>
#include <sstream>

void commandThread(SharedState &state)
{
    std::cout << "Commands: circle <radius> | goto <north> <east> | focus <id> | status | quit\n";
    std::string line;

    while (state.running && std::getline(std::cin, line))
    {
        std::istringstream iss(line);
        std::string cmd;

        iss >> cmd;

        Task new_task;
        bool valid = true;

        if (cmd == "circle")
        {
            float radius;

            if (iss >> radius)
            {
                new_task.type = TaskType::CUSTOM_CIRCLE;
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
                std::cout << "Формат: focus <id>\n";
                valid = false;
            }
        }
        else if (cmd == "status")
        {
            std::lock_guard<std::mutex> lock(state.task.mtx);

            printTaskStatus(state.task.current);
            valid = false;
        }
        else if (cmd == "quit" || cmd == "exit")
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