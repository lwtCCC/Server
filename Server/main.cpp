#include "IOCPServer.h"
#include "Logger.h"

static IOCPServer* g_pServer = nullptr;

// Console close handler
BOOL WINAPI ConsoleHandler(DWORD ctrlType) {
    if (ctrlType == CTRL_C_EVENT || ctrlType == CTRL_CLOSE_EVENT) {
        printf("\n[Server] Shutting down...\n");
        if (g_pServer) {
            g_pServer->Shutdown();
        }
        return TRUE;
    }
    return FALSE;
}

int main(int argc, char* argv[]) {
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCtrlHandler(ConsoleHandler, TRUE);

    int port = DEFAULT_PORT;
    if (argc >= 2) {
        port = atoi(argv[1]);
    }

    printf("========================================\n");
    printf("   Online Exam System - Server\n");
    printf("   IOCP Completion Port Model\n");
    printf("========================================\n\n");

    IOCPServer server;
    g_pServer = &server;

    if (!server.Initialize(port)) {
        printf("[Error] Server initialization failed!\n");
        system("pause");
        return 1;
    }

    printf("[Server] Started on port %d. Press Ctrl+C to stop.\n\n", port);

    server.Run();

    printf("[Server] Exited\n");
    return 0;
}
