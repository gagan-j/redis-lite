#pragma once

#include <string>

void set_key(const std::string &key,
             const std::string &value);

std::string get_key(const std::string &key);

bool del_key(const std::string &key);
bool set_expiry(const std::string &key, int time);
void cleanup_expired_keys();