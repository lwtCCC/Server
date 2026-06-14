#pragma once
#include "Defines.h"

// OVERLAPPED context for each I/O operation
struct PerIOContext : OVERLAPPED {
    IOOperation opType;
    WSABUF      wsaBuf;
    char        buffer[MAX_BUFFER_SIZE];

    PerIOContext() {
        ZeroMemory(this, sizeof(OVERLAPPED));
        wsaBuf.buf = buffer;
        wsaBuf.len = MAX_BUFFER_SIZE;
    }
};

// Per-connection session state
struct Session {
    SOCKET       socket;
    sockaddr_in  addr;
    char         studentId[32];
    char         studentName[64];
    bool         isLoggedIn;
    bool         isInExam;
    time_t       examStartTime;
    int          examDuration;
    std::vector<Question> currentPaper;

    // Receive buffer for handling TCP packet fragmentation
    char         recvBuf[RECV_BUFFER_SIZE];
    int          recvLen;

    // Send lock for thread-safe sending
    CRITICAL_SECTION sendLock;

    Session() {
        socket        = INVALID_SOCKET;
        isLoggedIn    = false;
        isInExam      = false;
        examStartTime = 0;
        examDuration  = DEFAULT_EXAM_TIME;
        recvLen       = 0;
        studentId[0]  = '\0';
        studentName[0] = '\0';
        InitializeCriticalSection(&sendLock);
    }

    ~Session() {
        DeleteCriticalSection(&sendLock);
    }

    // Returns remaining seconds, 0 if timed out
    int GetRemainingTime() const {
        if (!isInExam) return 0;
        time_t now = time(nullptr);
        int elapsed = (int)(now - examStartTime);
        int remaining = examDuration - elapsed;
        return remaining > 0 ? remaining : 0;
    }

    bool IsExamTimeout() const {
        return isInExam && GetRemainingTime() <= 0;
    }
};
