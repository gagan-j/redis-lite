#include "../include/lru_cache.h"
#include "../include/database.h"
#include <unordered_map>
#include <list>
#include <string>
#include <mutex>

static std::list<std::string> lru_list;
static std::unordered_map<std::string, std::list<std::string>::iterator> lru_map;
static std::mutex lru_mutex;

static size_t capacity = 1000;

void lru_set_capacity(size_t cap)
{
    std::lock_guard<std::mutex> lock(lru_mutex);
    capacity = cap;
}

void lru_put(const std::string &key)
{
    std::string key_to_evict = "";

    {
        std::lock_guard<std::mutex> lock(lru_mutex);

        if (lru_map.find(key) != lru_map.end())
        {
            lru_list.erase(lru_map[key]);
        }

        // insert at front (most recent)
        lru_list.push_front(key);
        lru_map[key] = lru_list.begin();

        // eviction
        if (lru_list.size() > capacity)
        {
            key_to_evict = lru_list.back();
            lru_list.pop_back();
            lru_map.erase(key_to_evict);
        }
    }

    if (!key_to_evict.empty())
    {
        del_key(key_to_evict);
    }
}

bool lru_get(const std::string &key)
{
    std::lock_guard<std::mutex> lock(lru_mutex);

    if (lru_map.find(key) == lru_map.end())
        return false;

    // move to front (most recent)
    lru_list.erase(lru_map[key]);
    lru_list.push_front(key);
    lru_map[key] = lru_list.begin();

    return true;
}

void lru_remove(const std::string &key)
{
    std::lock_guard<std::mutex> lock(lru_mutex);

    if (lru_map.find(key) == lru_map.end())
        return;

    lru_list.erase(lru_map[key]);
    lru_map.erase(key);
}