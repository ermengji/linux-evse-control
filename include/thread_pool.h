#pragma once // 防止头文件重复包含

#include <condition_variable> // 提供线程等待和唤醒机制
#include <cstddef> // 提供std::size_t
#include <functional> // 提供std::function
#include <mutex> // 提供std::mutex和std::unique_lock
#include <queue> // 提供std::queue任务队列
#include <thread> // 提供std::thread
#include <vector> // 提供std::vector
#include <thread_pool.h>


namespace evse{

    class ThreadPool {
        public:
        explicit ThreadPool(std::size_t workerCount);
        ~ThreadPool();
        ThreadPool(const ThreadPool &) = delete;
        ThreadPool &operator = (const ThreadPool &) = delete;
        void submit(std::function<void()> task);

        private:
        void workerLoop();
        std::vector<std::thread> workers_;
        std::queue<std::function<void()>> tasks_;
        std::mutex mutex_;
        std::condition_variable condition_;
        bool stopping_{false};
    };
}