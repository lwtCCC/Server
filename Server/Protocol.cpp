#include "Protocol.h"
#include <cstring>
#include <cstdlib>
#include <sstream>

char* BuildPacket(WORD type, WORD status, const char* data, DWORD dataLen,
                  DWORD& outTotalLen) {
    outTotalLen = HEADER_SIZE + dataLen;
    char* buf = new char[outTotalLen];

    PacketHeader* hdr = reinterpret_cast<PacketHeader*>(buf);
    hdr->length = dataLen;
    hdr->type   = type;
    hdr->status = status;

    if (data && dataLen > 0) {
        memcpy(buf + HEADER_SIZE, data, dataLen);
    }

    return buf;
}

bool SendPacket(SOCKET sock, WORD type, WORD status, const char* data, DWORD dataLen) {
    DWORD totalLen = 0;
    char* buf = BuildPacket(type, status, data, dataLen, totalLen);

    DWORD sent = 0;
    DWORD remaining = totalLen;
    while (remaining > 0) {
        int ret = send(sock, buf + sent, remaining, 0);
        if (ret == SOCKET_ERROR) {
            delete[] buf;
            return false;
        }
        sent += ret;
        remaining -= ret;
    }

    delete[] buf;
    return true;
}

bool SendPacketStr(SOCKET sock, WORD type, WORD status, const std::string& data) {
    return SendPacket(sock, type, status, data.c_str(),
                      static_cast<DWORD>(data.length()));
}

std::string EncodeLoginReq(const char* id, const char* password) {
    return std::string(id) + "|" + password;
}

std::string EncodeLoginResp(WORD status, const char* name) {
    return std::to_string(status) + "|" + name;
}

std::string EncodeExamReq() {
    return "";
}

std::string EncodeExamData(const std::vector<Question>& questions) {
    std::ostringstream oss;
    oss << questions.size() << "\n";
    for (const auto& q : questions) {
        oss << q.id << "|" << q.type << "|" << q.content << "|"
            << q.options[0] << "|" << q.options[1] << "|"
            << q.options[2] << "|" << q.options[3] << "|"
            << q.score << "\n";
    }
    return oss.str();
}

std::string EncodeSubmitReq(const char* studentId,
                            const std::vector<std::pair<int, std::string>>& answers) {
    std::ostringstream oss;
    oss << studentId << "\n";
    oss << answers.size() << "\n";
    for (const auto& a : answers) {
        oss << a.first << "|" << a.second << "\n";
    }
    return oss.str();
}

std::string EncodeScoreResp(const ExamRecord& record) {
    std::ostringstream oss;
    oss << record.totalScore << "|"
        << record.obtainedScore << "|"
        << record.totalQuestions << "|"
        << record.correctCount;
    return oss.str();
}

std::vector<Question> DecodeExamData(const char* data) {
    std::vector<Question> questions;
    std::string raw(data);
    auto lines = SplitString(raw, '\n');

    if (lines.empty()) return questions;

    int count = std::atoi(lines[0].c_str());
    for (int i = 0; i < count && (i + 1) < (int)lines.size(); i++) {
        auto fields = SplitString(lines[i + 1], '|');
        if (fields.size() < 9) continue;

        Question q;
        q.id      = std::atoi(fields[0].c_str());
        q.type    = std::atoi(fields[1].c_str());
        strncpy_s(q.content, fields[2].c_str(), sizeof(q.content) - 1);
        strncpy_s(q.options[0], fields[3].c_str(), sizeof(q.options[0]) - 1);
        strncpy_s(q.options[1], fields[4].c_str(), sizeof(q.options[1]) - 1);
        strncpy_s(q.options[2], fields[5].c_str(), sizeof(q.options[2]) - 1);
        strncpy_s(q.options[3], fields[6].c_str(), sizeof(q.options[3]) - 1);
        q.answer[0] = '\0';
        q.score     = std::atoi(fields[7].c_str());

        questions.push_back(q);
    }

    return questions;
}

std::string EncodeTrainData(const std::vector<Question>& questions) {
    std::ostringstream oss;
    oss << questions.size() << "\n";
    for (const auto& q : questions) {
        oss << q.id << "|" << q.type << "|" << q.content << "|"
            << q.options[0] << "|" << q.options[1] << "|"
            << q.options[2] << "|" << q.options[3] << "|"
            << q.score << "|" << q.answer << "\n";
    }
    return oss.str();
}

std::vector<Question> DecodeTrainData(const char* data) {
    std::vector<Question> questions;
    std::string raw(data);
    auto lines = SplitString(raw, '\n');

    if (lines.empty()) return questions;

    int count = std::atoi(lines[0].c_str());
    for (int i = 0; i < count && (i + 1) < (int)lines.size(); i++) {
        auto fields = SplitString(lines[i + 1], '|');
        if (fields.size() < 9) continue;

        Question q;
        q.id      = std::atoi(fields[0].c_str());
        q.type    = std::atoi(fields[1].c_str());
        strncpy_s(q.content, fields[2].c_str(), sizeof(q.content) - 1);
        strncpy_s(q.options[0], fields[3].c_str(), sizeof(q.options[0]) - 1);
        strncpy_s(q.options[1], fields[4].c_str(), sizeof(q.options[1]) - 1);
        strncpy_s(q.options[2], fields[5].c_str(), sizeof(q.options[2]) - 1);
        strncpy_s(q.options[3], fields[6].c_str(), sizeof(q.options[3]) - 1);
        q.score     = std::atoi(fields[7].c_str());
        if (fields.size() >= 9) {
            strncpy_s(q.answer, fields[8].c_str(), sizeof(q.answer) - 1);
        }

        questions.push_back(q);
    }

    return questions;
}

std::vector<std::string> SplitString(const std::string& s, char delim) {
    std::vector<std::string> result;
    std::istringstream iss(s);
    std::string token;
    while (std::getline(iss, token, delim)) {
        result.push_back(token);
    }
    return result;
}
