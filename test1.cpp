#include <atomic>
#include <chrono>
#include <iostream>
#include <mutex>
#include <thread>
#include <vector>

using namespace std::chrono_literals;

struct State
{
    std::mutex mtx;
    int counter = 1;
};

State state;
std::atomic<bool> is_running{true};

void counterThread()
{
    while (is_running)
    {
        {
            std::lock_guard<std::mutex> lock(state.mtx);
            state.counter++;
        }
        std::this_thread::sleep_for(100ms);
    }
}

int main()
{
    std::thread counter(counterThread);

    while (is_running)
    {
        {
            std::lock_guard<std::mutex> lock(state.mtx);
            std::cout << state.counter << std::endl;
        }

        std::this_thread::sleep_for(10ms);
    }

    counter.join();
    return 0;
}