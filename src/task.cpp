#include "task.h"
#include <iostream>

std::string taskTypeName(TaskType t)
{
    switch (t)
    {
    case TaskType::SEARCH:
        return "SEARCH";
    case TaskType::GOTO:
        return "GOTO";
    case TaskType::ORBIT_TARGET:
        return "ORBIT_TARGET";
    case TaskType::CUSTOM_CIRCLE:
        return "CUSTOM_CIRCLE";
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