#pragma once
#include "Defines.h"
#include <cstdio>

// Simple logger: outputs to console and file
class Logger {
public:
    static Logger& Instance();

    void Init(const char* filePath);
    void Log(const char* format, ...);
    void Close();

private:
    Logger() = default;
    FILE* m_file = nullptr;
    std::mutex m_mutex;
};
