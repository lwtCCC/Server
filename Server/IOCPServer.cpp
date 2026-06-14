#include "IOCPServer.h"
#include "Protocol.h"
#include "Logger.h"

IOCPServer::IOCPServer()
    : m_iocp(nullptr)
    , m_listenSocket(INVALID_SOCKET)
    , m_running(false) {
}

IOCPServer::~IOCPServer() {
    Shutdown();
}

// ============================================================
// Initialize
// ============================================================
bool IOCPServer::Initialize(int port) {
    Logger::Instance().Init("server.log");
    Logger::Instance().Log("[Server] Initializing...");

    if (!m_questionBank.LoadFromFile("questions.dat")) {
        m_questionBank.LoadFromFile("..\\Data\\questions.dat");
    }

    if (!m_studentManager.LoadFromFile("students.dat")) {
        m_studentManager.LoadFromFile("..\\Data\\students.dat");
    }

    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        Logger::Instance().Log("[Server] WSAStartup failed");
        return false;
    }

    m_listenSocket = WSASocket(AF_INET, SOCK_STREAM, IPPROTO_TCP,
                               nullptr, 0, WSA_FLAG_OVERLAPPED);
    if (m_listenSocket == INVALID_SOCKET) {
        Logger::Instance().Log("[Server] WSASocket failed: %d", WSAGetLastError());
        return false;
    }

    sockaddr_in addr = {};
    addr.sin_family      = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port        = htons((u_short)port);

    if (bind(m_listenSocket, (sockaddr*)&addr, sizeof(addr)) == SOCKET_ERROR) {
        Logger::Instance().Log("[Server] bind failed: %d", WSAGetLastError());
        return false;
    }

    if (listen(m_listenSocket, SOMAXCONN) == SOCKET_ERROR) {
        Logger::Instance().Log("[Server] listen failed: %d", WSAGetLastError());
        return false;
    }

    m_iocp = CreateIoCompletionPort(INVALID_HANDLE_VALUE, nullptr, 0, 0);
    if (!m_iocp) {
        Logger::Instance().Log("[Server] CreateIoCompletionPort failed: %d", GetLastError());
        return false;
    }

    Logger::Instance().Log("[Server] Initialized on port %d", port);
    return true;
}

// ============================================================
// Run
// ============================================================
void IOCPServer::Run() {
    m_running = true;

    SYSTEM_INFO si;
    GetSystemInfo(&si);
    int threadCount = si.dwNumberOfProcessors * 2;
    if (threadCount < 2) threadCount = 2;
    if (threadCount > 8) threadCount = 8;

    Logger::Instance().Log("[Server] Creating %d worker threads", threadCount);

    for (int i = 0; i < threadCount; i++) {
        HANDLE hThread = CreateThread(nullptr, 0, WorkerThreadProc, this, 0, nullptr);
        if (hThread) {
            m_workerThreads.push_back(hThread);
        }
    }

    Logger::Instance().Log("[Server] Accepting connections...");

    while (m_running) {
        sockaddr_in clientAddr = {};
        int addrLen = sizeof(clientAddr);

        SOCKET clientSocket = WSAAccept(m_listenSocket, (sockaddr*)&clientAddr,
                                         &addrLen, nullptr, 0);
        if (clientSocket == INVALID_SOCKET) {
            if (m_running) {
                Logger::Instance().Log("[Server] accept failed: %d", WSAGetLastError());
            }
            continue;
        }

        Session* session = new Session();
        session->socket = clientSocket;
        session->addr   = clientAddr;

        CreateIoCompletionPort((HANDLE)clientSocket, m_iocp,
                               (ULONG_PTR)session, 0);

        {
            std::lock_guard<std::mutex> lock(m_sessionsMutex);
            m_sessions[clientSocket] = session;
        }

        char ipStr[32];
        inet_ntop(AF_INET, &clientAddr.sin_addr, ipStr, sizeof(ipStr));
        Logger::Instance().Log("[Conn] New client: %s:%d (sock=%d)",
                               ipStr, ntohs(clientAddr.sin_port), (int)clientSocket);

        PostRecv(session);
    }

    Logger::Instance().Log("[Server] Waiting for worker threads...");
    for (HANDLE h : m_workerThreads) {
        WaitForSingleObject(h, 3000);
        CloseHandle(h);
    }
    m_workerThreads.clear();
}

// ============================================================
// Shutdown
// ============================================================
void IOCPServer::Shutdown() {
    m_running = false;

    if (m_listenSocket != INVALID_SOCKET) {
        closesocket(m_listenSocket);
        m_listenSocket = INVALID_SOCKET;
    }

    if (m_iocp) {
        for (size_t i = 0; i < m_workerThreads.size(); i++) {
            PostQueuedCompletionStatus(m_iocp, 0, 0, nullptr);
        }
    }

    {
        std::lock_guard<std::mutex> lock(m_sessionsMutex);
        for (auto& kv : m_sessions) {
            Session* s = kv.second;
            closesocket(s->socket);
            delete s;
        }
        m_sessions.clear();
        m_loggedInIds.clear();
    }

    if (m_iocp) {
        CloseHandle(m_iocp);
        m_iocp = nullptr;
    }

    WSACleanup();
    Logger::Instance().Log("[Server] Shutdown complete");
    Logger::Instance().Close();
}

// ============================================================
// Worker thread
// ============================================================
DWORD WINAPI IOCPServer::WorkerThreadProc(LPVOID param) {
    IOCPServer* server = (IOCPServer*)param;

    while (server->m_running) {
        DWORD       bytesTransferred = 0;
        ULONG_PTR   completionKey    = 0;
        OVERLAPPED* pOverlapped      = nullptr;

        BOOL ok = GetQueuedCompletionStatus(server->m_iocp,
                                             &bytesTransferred,
                                             &completionKey,
                                             &pOverlapped,
                                             INFINITE);

        if (pOverlapped == nullptr && completionKey == 0) {
            break;
        }

        Session* session = (Session*)completionKey;
        if (!session) continue;

        PerIOContext* ioCtx = CONTAINING_RECORD(pOverlapped, PerIOContext, Internal);

        if (!ok || bytesTransferred == 0) {
            server->DisconnectClient(session);
            delete ioCtx;
            continue;
        }

        if (ioCtx->opType == IO_RECV) {
            server->ProcessRecv(session, ioCtx, bytesTransferred);
        }
    }

    return 0;
}

// ============================================================
// Post async recv
// ============================================================
bool IOCPServer::PostRecv(Session* session) {
    PerIOContext* ioCtx = new PerIOContext();
    ioCtx->opType = IO_RECV;

    DWORD flags = 0;
    DWORD bytesRecvd = 0;

    int ret = WSARecv(session->socket, &ioCtx->wsaBuf, 1,
                      &bytesRecvd, &flags, ioCtx, nullptr);
    if (ret == SOCKET_ERROR && WSAGetLastError() != WSA_IO_PENDING) {
        delete ioCtx;
        return false;
    }

    return true;
}

// ============================================================
// Synchronous send (thread-safe)
// ============================================================
bool IOCPServer::SendToClient(Session* session, WORD type, WORD status,
                               const char* data, DWORD dataLen) {
    EnterCriticalSection(&session->sendLock);

    DWORD totalLen = 0;
    char* buf = BuildPacket(type, status, data, dataLen, totalLen);

    DWORD sent = 0;
    bool ok = true;
    while (sent < totalLen) {
        int ret = send(session->socket, buf + sent, totalLen - sent, 0);
        if (ret == SOCKET_ERROR) {
            ok = false;
            break;
        }
        sent += ret;
    }

    delete[] buf;
    LeaveCriticalSection(&session->sendLock);
    return ok;
}

// ============================================================
// Process receive completion
// ============================================================
void IOCPServer::ProcessRecv(Session* session, PerIOContext* ioCtx, DWORD bytes) {
    if (session->recvLen + (int)bytes > RECV_BUFFER_SIZE) {
        Logger::Instance().Log("[Warn] Recv buffer overflow, sock=%d", (int)session->socket);
        DisconnectClient(session);
        delete ioCtx;
        return;
    }

    memcpy(session->recvBuf + session->recvLen, ioCtx->buffer, bytes);
    session->recvLen += bytes;

    while (session->recvLen >= (int)HEADER_SIZE) {
        PacketHeader* hdr = reinterpret_cast<PacketHeader*>(session->recvBuf);
        DWORD dataLen = hdr->length;

        if (dataLen > (DWORD)MAX_PACKET_SIZE) {
            Logger::Instance().Log("[Warn] Abnormal packet length: %u", dataLen);
            DisconnectClient(session);
            delete ioCtx;
            return;
        }

        if (session->recvLen < (int)(HEADER_SIZE + dataLen)) {
            break;
        }

        char* pktData = session->recvBuf + HEADER_SIZE;
        ProcessPacket(session, pktData, dataLen, hdr->type);

        int totalPkt = HEADER_SIZE + dataLen;
        int remaining = session->recvLen - totalPkt;
        if (remaining > 0) {
            memmove(session->recvBuf, session->recvBuf + totalPkt, remaining);
        }
        session->recvLen = remaining;
    }

    delete ioCtx;

    if (session->socket != INVALID_SOCKET) {
        PostRecv(session);
    }
}

// ============================================================
// Packet dispatch
// ============================================================
void IOCPServer::ProcessPacket(Session* session, const char* data, DWORD len, WORD type) {
    switch (type) {
    case MSG_LOGIN_REQ:
        HandleLogin(session, data, len);
        break;
    case MSG_EXAM_REQ:
        HandleExamRequest(session);
        break;
    case MSG_TRAIN_REQ:
        HandleTrainRequest(session);
        break;
    case MSG_SUBMIT_REQ:
        HandleSubmit(session, data, len);
        break;
    case MSG_HEARTBEAT:
        HandleHeartbeat(session);
        break;
    default:
        Logger::Instance().Log("[Warn] Unknown message type: 0x%04X", type);
        break;
    }
}

// ============================================================
// Handle: Login
// ============================================================
void IOCPServer::HandleLogin(Session* session, const char* data, DWORD len) {
    std::string raw(data, len);
    auto fields = SplitString(raw, '|');
    if (fields.size() < 2) {
        std::string resp = EncodeLoginResp(LOGIN_BAD_ID, "");
        SendToClient(session, MSG_LOGIN_RESP, LOGIN_BAD_ID,
                     resp.c_str(), (DWORD)resp.length());
        return;
    }

    const std::string& stuId = fields[0];
    const std::string& pwd   = fields[1];

    // Prevent duplicate login
    {
        std::lock_guard<std::mutex> lock(m_sessionsMutex);
        if (m_loggedInIds.find(stuId) != m_loggedInIds.end()) {
            std::string resp = EncodeLoginResp(LOGIN_ALREADY, "");
            SendToClient(session, MSG_LOGIN_RESP, LOGIN_ALREADY,
                         resp.c_str(), (DWORD)resp.length());
            Logger::Instance().Log("[Login] %s already online, rejected", stuId.c_str());
            return;
        }
    }

    char nameBuf[64] = {};
    WORD result = m_studentManager.ValidateLogin(stuId.c_str(), pwd.c_str(), nameBuf);

    std::string resp = EncodeLoginResp(result, nameBuf);
    SendToClient(session, MSG_LOGIN_RESP, result,
                 resp.c_str(), (DWORD)resp.length());

    if (result == LOGIN_OK) {
        strncpy_s(session->studentId, stuId.c_str(), sizeof(session->studentId) - 1);
        strncpy_s(session->studentName, nameBuf, sizeof(session->studentName) - 1);
        session->isLoggedIn = true;

        std::lock_guard<std::mutex> lock(m_sessionsMutex);
        m_loggedInIds.insert(stuId);
        Logger::Instance().Log("[Login] %s (%s) login OK", nameBuf, stuId.c_str());
    } else {
        Logger::Instance().Log("[Login] %s login FAIL, code=%d", stuId.c_str(), result);
    }
}

// ============================================================
// Handle: Exam request
// ============================================================
void IOCPServer::HandleExamRequest(Session* session) {
    if (!session->isLoggedIn) {
        SendToClient(session, MSG_EXAM_DATA, 1, nullptr, 0);
        return;
    }

    if (session->isInExam) {
        std::string data = EncodeExamData(session->currentPaper);
        SendToClient(session, MSG_EXAM_DATA, 0, data.c_str(), (DWORD)data.length());
        return;
    }

    session->currentPaper = m_questionBank.GetRandomQuestions(MAX_QUESTION_COUNT);
    session->isInExam     = true;
    session->examStartTime = time(nullptr);
    session->examDuration  = DEFAULT_EXAM_TIME;

    std::string data = EncodeExamData(session->currentPaper);
    SendToClient(session, MSG_EXAM_DATA, 0, data.c_str(), (DWORD)data.length());

    Logger::Instance().Log("[Exam] %s started, %d questions, %d sec",
                           session->studentName,
                           (int)session->currentPaper.size(),
                           session->examDuration);
}

// ============================================================
// Handle: Training mode request
// ============================================================
void IOCPServer::HandleTrainRequest(Session* session) {
    if (!session->isLoggedIn) {
        SendToClient(session, MSG_TRAIN_DATA, 1, nullptr, 0);
        return;
    }

    auto questions = m_questionBank.GetRandomQuestionsWithAnswers(MAX_QUESTION_COUNT);
    session->currentPaper = questions;  // keep for potential later use

    std::string data = EncodeTrainData(questions);
    SendToClient(session, MSG_TRAIN_DATA, 0, data.c_str(), (DWORD)data.length());

    Logger::Instance().Log("[Train] %s requested training mode, %d questions",
                           session->studentName, (int)questions.size());
}

// ============================================================
// Handle: Submit & grading
// ============================================================
void IOCPServer::HandleSubmit(Session* session, const char* data, DWORD len) {
    if (!session->isInExam) {
        SendToClient(session, MSG_SCORE_RESP, 1, nullptr, 0);
        return;
    }

    std::string raw(data, len);
    auto lines = SplitString(raw, '\n');
    if (lines.size() < 2) {
        SendToClient(session, MSG_SCORE_RESP, 2, nullptr, 0);
        return;
    }

    int answerCount = std::atoi(lines[1].c_str());
    std::map<int, std::string> submittedAnswers;

    for (int i = 0; i < answerCount && (i + 2) < (int)lines.size(); i++) {
        auto parts = SplitString(lines[i + 2], '|');
        if (parts.size() >= 2) {
            submittedAnswers[std::atoi(parts[0].c_str())] = parts[1];
        }
    }

    ExamRecord record = {};
    strncpy_s(record.studentId, session->studentId, sizeof(record.studentId) - 1);

    time_t now = time(nullptr);
    struct tm tm_info;
    localtime_s(&tm_info, &now);
    strftime(record.examTime, sizeof(record.examTime), "%Y-%m-%d %H:%M:%S", &tm_info);

    for (const auto& q : session->currentPaper) {
        auto it = submittedAnswers.find(q.id);
        const Question* fullQ = m_questionBank.GetQuestionById(q.id);

        record.totalScore += q.score;
        if (fullQ && it != submittedAnswers.end()) {
            std::string userAns = it->second;
            std::string correct = fullQ->answer;
            // Trim spaces
            userAns.erase(std::remove_if(userAns.begin(), userAns.end(), ::isspace), userAns.end());
            std::string correctTrimmed = correct;
            correctTrimmed.erase(std::remove_if(correctTrimmed.begin(), correctTrimmed.end(), ::isspace), correctTrimmed.end());
            // Case-insensitive compare
            for (auto& c : userAns) c = (char)toupper(c);
            for (auto& c : correctTrimmed) c = (char)toupper(c);

            if (userAns == correctTrimmed) {
                record.obtainedScore += q.score;
                record.correctCount++;
            }
        }
    }
    record.totalQuestions = (int)session->currentPaper.size();

    session->isInExam = false;
    session->currentPaper.clear();

    {
        std::lock_guard<std::mutex> lock(m_sessionsMutex);
        m_loggedInIds.erase(session->studentId);
    }

    std::string resp = EncodeScoreResp(record);
    SendToClient(session, MSG_SCORE_RESP, 0, resp.c_str(), (DWORD)resp.length());

    Logger::Instance().Log("[Submit] %s: %d/%d, correct %d/%d",
                           session->studentName,
                           record.obtainedScore, record.totalScore,
                           record.correctCount, record.totalQuestions);
}

// ============================================================
// Handle: Heartbeat
// ============================================================
void IOCPServer::HandleHeartbeat(Session* session) {
    SendToClient(session, MSG_HEARTBEAT_RESP, 0, nullptr, 0);
}

// ============================================================
// Disconnect client
// ============================================================
void IOCPServer::DisconnectClient(Session* session) {
    if (!session) return;
    if (session->socket == INVALID_SOCKET) return;

    {
        std::lock_guard<std::mutex> lock(m_sessionsMutex);
        if (session->studentId[0] != '\0') {
            m_loggedInIds.erase(session->studentId);
        }
        m_sessions.erase(session->socket);
    }

    char ipStr[32];
    inet_ntop(AF_INET, &session->addr.sin_addr, ipStr, sizeof(ipStr));
    Logger::Instance().Log("[Disc] %s (sock=%d)", ipStr, (int)session->socket);

    EnterCriticalSection(&session->sendLock);
    closesocket(session->socket);
    session->socket = INVALID_SOCKET;
    LeaveCriticalSection(&session->sendLock);

    delete session;
}
