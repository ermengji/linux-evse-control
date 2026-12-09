#include "thread_pool.h"

#include <atomic>
#include <cassert>
#include <chrono>
#include <iostream>
#include <thread>


int main() {
    std::atomic<int> completedTasks{0};

    {
        evse::ThreadPool pool(4);

        for (int index = 0; index < 20; ++index) {
            pool.submit(
                [&completedTasks] {
                    std::this_thread::sleep_for(
                        std::chrono::milliseconds(5)
                    );

                    ++completedTasks;
                }
            );
        }
    }

    assert(completedTasks.load() == 20);

    std::cout << "thread pool test passed\n";

    return 0;
}