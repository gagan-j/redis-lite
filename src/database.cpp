#include "../include/database.h"
#include "../include/lru_cache.h"
#include <unordered_map>
#include <string>
#include <mutex>
#include <chrono>
#include <queue>
#include <vector>
#include <condition_variable>

using namespace std::chrono;

std::mutex mutex_db;
std::condition_variable cv;

struct value
{
    std::string data;
    bool has_expiry;
    steady_clock::time_point expiry;
};
std::unordered_map<std::string, value> DB;

std::priority_queue<
    std::pair<steady_clock::time_point, std::string>,
    std::vector<std::pair<steady_clock::time_point, std::string>>,
    std::greater<>>
    expiry_heap;

void cleanup_expired_keys()
{
    while (true)
    {
        std::vector<std::string> keys_to_remove;

        {
            std::unique_lock<std::mutex> lock(mutex_db);
            while (expiry_heap.empty())
            {
                cv.wait(lock);
            }
            auto next_expiry = expiry_heap.top().first;
            if (cv.wait_until(lock, next_expiry) == std::cv_status::timeout)
            {
                while (!expiry_heap.empty() && expiry_heap.top().first <= steady_clock::now())
                {
                    auto [expiry_time, key] = expiry_heap.top();
                    expiry_heap.pop();

                    if (DB.find(key) != DB.end() && DB[key].has_expiry && DB[key].expiry == expiry_time)
                    {
                        DB.erase(key);
                        keys_to_remove.push_back(key); // Mark for LRU removal
                    }
                }
            }
        }

        for (const std::string &expired_key : keys_to_remove)
        {
            lru_remove(expired_key);
        }
    }
}

void set_key(const std::string &key, const std::string &value)
{
    std::lock_guard<std::mutex> lock(mutex_db);
    DB[key].data = value;
    DB[key].has_expiry = false;
}

std::string get_key(const std::string &key)
{
    bool is_expired = false;
    std::string result = "";

    {
        std::lock_guard<std::mutex> lock(mutex_db);
        if (DB.find(key) != DB.end())
        {
            if (DB[key].has_expiry && DB[key].expiry < steady_clock::now())
            {
                DB.erase(key);
                is_expired = true;
            }
            else
            {
                result = DB[key].data;
            }
        }
    }

    if (is_expired)
    {
        lru_remove(key);
    }

    return result;
}

bool del_key(const std::string &key)
{
    std::lock_guard<std::mutex> lock(mutex_db);
    if (DB.find(key) != DB.end())
    {
        DB.erase(key);
        return true;
    }
    else
    {
        return false;
    }
}

bool set_expiry(const std::string &key, int time)
{
    std::lock_guard<std::mutex> lock(mutex_db);
    if (DB.find(key) != DB.end())
    {
        DB[key].has_expiry = true;
        auto expiry_time = steady_clock::now() + seconds(time);
        DB[key].expiry = expiry_time;
        bool is_new_earliest = expiry_heap.empty() || expiry_time < expiry_heap.top().first;
        expiry_heap.push({expiry_time, key});

        if (is_new_earliest)
        {
            cv.notify_one();
        }
        return true;
    }
    return false;
}
