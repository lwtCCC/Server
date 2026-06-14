#pragma once
#include "Defines.h"

// Build a complete packet (header + data), caller must delete[] the result
char* BuildPacket(WORD type, WORD status, const char* data, DWORD dataLen, DWORD& outTotalLen);

// Send a packet to socket (blocking, loops until all bytes sent)
bool SendPacket(SOCKET sock, WORD type, WORD status, const char* data, DWORD dataLen);

// Send a string packet
bool SendPacketStr(SOCKET sock, WORD type, WORD status, const std::string& data);

// --- Business message encoders/decoders ---

// C->S: login "id|password"
std::string EncodeLoginReq(const char* id, const char* password);

// S->C: login response "status|name"
std::string EncodeLoginResp(WORD status, const char* name);

// C->S: request exam (empty body)
std::string EncodeExamReq();

// S->C: exam paper data (without correct answers)
std::string EncodeExamData(const std::vector<Question>& questions);

// C->S: submit answers "studentId\ncount\nid|answer\n..."
std::string EncodeSubmitReq(const char* studentId,
                            const std::vector<std::pair<int, std::string>>& answers);

// S->C: score "total|obtained|questionCount|correctCount"
std::string EncodeScoreResp(const ExamRecord& record);

// Parse exam data string into question list (client side)
std::vector<Question> DecodeExamData(const char* data);

// S->C: training questions (with correct answers)
std::string EncodeTrainData(const std::vector<Question>& questions);

// Parse training data (client side, includes answer field)
std::vector<Question> DecodeTrainData(const char* data);

// Split string by delimiter
std::vector<std::string> SplitString(const std::string& s, char delim);
