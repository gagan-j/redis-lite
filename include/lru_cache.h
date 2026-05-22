#pragma once
#include <string>

void lru_put(const std::string &key);
bool lru_get(const std::string &key);
void lru_remove(const std::string &key);
void lru_set_capacity(size_t cap);