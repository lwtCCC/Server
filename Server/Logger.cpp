#include "Logger.h"
#include <cstdarg>

Logger& Logger::Instance() {
    static Logger inst;
    return inst;
}

void Logger::Init(const char* filePath) {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_file) fclose(m_file);
    fopen_s(&m_file, filePath, "w");
}

void Logger::Log(const char* format, ...) {
    std::lock_guard<std::mutex> lock(m_mutex);

    time_t now = time(nullptr);
    struct tm tm_info;
    localtime_s(&tm_info, &now);
    char timeBuf[32];
    strftime(timeBuf, sizeof(timeBuf), "%Y-%m-%d %H:%M:%S", &tm_info);

    char msgBuf[1024];
    va_list args;
    va_start(args, format);
    vsnprintf(msgBuf, sizeof(msgBuf), format, args);
    va_end(args);

    printf("[%s] %s\n", timeBuf, msgBuf);
    if (m_file) {
        fprintf(m_file, "[%s] %s\n", timeBuf, msgBuf);
        fflush(m_file);
    }
}

void Logger::Close() {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_file) {
        fclose(m_file);
        m_file = nullptr;
    }
}
