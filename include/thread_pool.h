#pragma once
#include <thread>
#include <mutex>
#include <vector>
#include <queue>

class ThreadPool
{
private:
    std::vector<std::thread> workers;
    std::queue<int> task_queue;
    std::mutex q_mutex;
    std::condition_variable cv;
    bool stop = false;

    void worker_thread();

public:
    ThreadPool(int num_threads);
    ~ThreadPool();
    void enqueue(int client_socket);
};