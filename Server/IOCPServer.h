#pragma once
#include "Defines.h"
#include "Session.h"
#include "QuestionBank.h"
#include "StudentManager.h"

class IOCPServer {
public:
    IOCPServer();
    ~IOCPServer();

    // Initialize: load data, create socket, init IOCP
    bool Initialize(int port);

    // Run server (blocking, accepts in main thread)
    void Run();

    // Stop server
    void Shutdown();

private:
    // Worker thread entry
    static DWORD WINAPI WorkerThreadProc(LPVOID param);

    // Post async receive
    bool PostRecv(Session* session);

    // Send data to client (synchronous, thread-safe)
    bool SendToClient(Session* session, WORD type, WORD status,
                      const char* data, DWORD dataLen);

    // Process receive completion
    void ProcessRecv(Session* session, PerIOContext* ioCtx, DWORD bytes);

    // Process a complete packet
    void ProcessPacket(Session* session, const char* data, DWORD len, WORD type);

    // Disconnect a client
    void DisconnectClient(Session* session);

    // --- Business handlers ---
    void HandleLogin(Session* session, const char* data, DWORD len);
    void HandleExamRequest(Session* session);
    void HandleTrainRequest(Session* session);
    void HandleSubmit(Session* session, const char* data, DWORD len);
    void HandleHeartbeat(Session* session);

    // --- Member variables ---
    HANDLE               m_iocp;
    SOCKET               m_listenSocket;
    std::vector<HANDLE>  m_workerThreads;
    volatile bool        m_running;

    QuestionBank         m_questionBank;
    StudentManager       m_studentManager;

    // Session tracking
    std::mutex                      m_sessionsMutex;
    std::map<SOCKET, Session*>      m_sessions;
    std::set<std::string>           m_loggedInIds;
};
