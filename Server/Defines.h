#pragma once

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <string>
#include <vector>
#include <map>
#include <set>
#include <mutex>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <algorithm>

#pragma comment(lib, "ws2_32.lib")

// Message types
enum MessageType : WORD {
    MSG_LOGIN_REQ       = 0x0001,
    MSG_LOGIN_RESP      = 0x0002,
    MSG_EXAM_REQ        = 0x0003,
    MSG_EXAM_DATA       = 0x0004,
    MSG_SUBMIT_REQ      = 0x0005,
    MSG_SCORE_RESP      = 0x0006,
    MSG_FORCE_SUBMIT    = 0x0007,
    MSG_HEARTBEAT       = 0x0008,
    MSG_HEARTBEAT_RESP  = 0x0009,
    MSG_TRAIN_REQ       = 0x000A,
    MSG_TRAIN_DATA      = 0x000B
};

// IO operation types for IOCP
enum IOOperation : BYTE {
    IO_RECV = 0,
    IO_SEND = 1
};

// Question types
enum QuestionType : int {
    QT_SINGLE = 0,
    QT_MULTI  = 1,
    QT_JUDGE  = 2
};

// Login status codes
enum LoginStatus : WORD {
    LOGIN_OK           = 0,
    LOGIN_BAD_ID       = 1,
    LOGIN_BAD_PASSWORD = 2,
    LOGIN_ALREADY      = 3
};

// Packet header (8 bytes)
#pragma pack(push, 1)
struct PacketHeader {
    DWORD length;
    WORD  type;
    WORD  status;
};
#pragma pack(pop)

static const DWORD HEADER_SIZE = sizeof(PacketHeader);

// Question data
struct Question {
    int  id;
    int  type;
    char content[512];
    char options[4][128];
    char answer[32];
    int  score;
};

// Student data
struct Student {
    char id[32];
    char name[64];
    char password[64];
};

// Exam record
struct ExamRecord {
    char studentId[32];
    char examTime[32];
    int  totalScore;
    int  obtainedScore;
    int  totalQuestions;
    int  correctCount;
};

// Constants
static const int DEFAULT_PORT        = 9000;
static const int MAX_BUFFER_SIZE     = 4096;
static const int RECV_BUFFER_SIZE    = 8192;
static const int MAX_PACKET_SIZE     = 65535;
static const int DEFAULT_EXAM_TIME   = 1800;
static const int WORKER_THREAD_COUNT = 4;
static const int MAX_QUESTION_COUNT  = 50;
