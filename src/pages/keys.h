#pragma once

#include <cstdint>
#include <functional>
#include <mutex>
#include <string>
#include <unordered_map>

namespace tdgm::pages
{
    // The browser keys entries by number and the game by text, so each list keeps the way back. Written on the game
    // thread when the list is set and read there when an action runs.
    struct Keys
    {
        std::mutex lock;
        std::unordered_map<uint64_t, std::string> text;

        uint64_t Add(const std::string& key)
        {
            const uint64_t number = std::hash<std::string>{}(key);
            text[number] = key;
            return number;
        }

        std::string Find(uint64_t number)
        {
            std::scoped_lock guard(lock);
            const auto at = text.find(number);
            return at == text.end() ? std::string() : at->second;
        }
    };
}
