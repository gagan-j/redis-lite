#include "../include/thread_pool.h"
#include "../include/handle_client.h"

ThreadPool::ThreadPool(int num_threads) : stop(false)
{
    for (int i = 0; i < num_threads; i++)
    {
        workers.emplace_back(&ThreadPool::worker_thread, this);
    }
}

ThreadPool::~ThreadPool()
{
    {
        std::lock_guard<std::mutex> lock(q_mutex);
        stop = true;
    }
    cv.notify_all();
    for (std::thread &worker : workers)
    {
        if (worker.joinable())
            worker.join();
    }
}

void ThreadPool::worker_thread()
{
    while (true)
    {
        int client_socket;
        {
            std::unique_lock<std::mutex> lock(q_mutex);
            cv.wait(lock, [&]
                    { return stop || !task_queue.empty(); });

            if (stop && task_queue.empty())
                return;

            client_socket = task_queue.front();
            task_queue.pop();
        }
        handle_client(client_socket);
    }
}

void ThreadPool::enqueue(int client_socket)
{
    {
        std::lock_guard<std::mutex> lock(q_mutex);
        if (stop)
            return;
        task_queue.push(client_socket);
    }
    cv.notify_one();
}