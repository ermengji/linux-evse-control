#include "thread_pool.h" // 引入ThreadPool类声明

#include <stdexcept> // 提供std::invalid_argument
#include <iostream>
namespace evse
{

    ThreadPool::ThreadPool(std::size_t workerCount)
    {
        if (workerCount == 0)
        {
            throw std::invalid_argument("worker count must be pos");
        }

        workers_.reserve(workerCount);

        for (std::size_t index = 0; index < workerCount; ++index)
        {
            workers_.emplace_back([this]
                                  { workerLoop(); });
        }
    }

    ThreadPool::~ThreadPool()
    {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            stopping_ = true;
        }

        condition_.notify_all();

        for (std::thread &worker : workers_)
        {
            if (worker.joinable())
            {
                worker.join();
            }
        }
    }
    void ThreadPool::submit(std::function<void()> task)
    {
        if (!task)
        {
            throw std::invalid_argument("task must not be empty");
        }

        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (stopping_)
            {
                throw std::runtime_error("cannnot submit task to  stopping pool");
            }

            tasks_.push(std::move(task));
        }
        condition_.notify_one();
    }

    void ThreadPool::workerLoop()
    {
        while (true)
        {
            std::function<void()> task;

            {
                std::unique_lock<std::mutex> lock(mutex_);
                condition_.wait(
                    lock,
                    [this]
                    {
                        return stopping_ || !tasks_.empty();
                    });

                if (stopping_ && tasks_.empty())
                {
                    return;
                }

                task = std::move(tasks_.front());
                tasks_.pop();
            }

            try
            {
                task();
            }
            catch (const std::exception &exception)
            {
                std::cerr
                    << "thread pool task failed: "
                    << exception.what()
                    << std::endl;
            }
            catch (...)
            {
                std::cerr
                    << "thread pool task failed: unknown exception"
                    << std::endl;
            }
        }
    }

}