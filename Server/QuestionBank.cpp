#include "QuestionBank.h"
#include "Protocol.h"
#include "Logger.h"
#include <algorithm>
#include <random>
#include <cstring>

bool QuestionBank::LoadFromFile(const char* filePath) {
    FILE* f = nullptr;
    fopen_s(&f, filePath, "rb");
    if (!f) {
        Logger::Instance().Log("[QB] Cannot open file: %s", filePath);
        return false;
    }

    m_questions.clear();
    m_idIndex.clear();

    char line[2048];
    while (fgets(line, sizeof(line), f)) {
        size_t len = strlen(line);
        while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r'))
            line[--len] = '\0';
        if (len == 0) continue;

        auto fields = SplitString(line, '|');
        if (fields.size() < 5) continue;

        Question q = {};
        q.id   = std::atoi(fields[0].c_str());
        q.type = std::atoi(fields[1].c_str());
        strncpy_s(q.content, fields[2].c_str(), sizeof(q.content) - 1);

        if (q.type == QT_JUDGE) {
            // Judgment: id|type|content|answer|score
            if (fields.size() >= 5) {
                strncpy_s(q.answer, fields[3].c_str(), sizeof(q.answer) - 1);
                q.score = std::atoi(fields[4].c_str());
            }
        } else {
            // Single/Multi: id|type|content|A|B|C|D|answer|score
            if (fields.size() >= 9) {
                strncpy_s(q.options[0], fields[3].c_str(), sizeof(q.options[0]) - 1);
                strncpy_s(q.options[1], fields[4].c_str(), sizeof(q.options[1]) - 1);
                strncpy_s(q.options[2], fields[5].c_str(), sizeof(q.options[2]) - 1);
                strncpy_s(q.options[3], fields[6].c_str(), sizeof(q.options[3]) - 1);
                strncpy_s(q.answer, fields[7].c_str(), sizeof(q.answer) - 1);
                q.score = std::atoi(fields[8].c_str());
            }
        }

        m_idIndex[q.id] = (int)m_questions.size();
        m_questions.push_back(q);
    }

    fclose(f);
    Logger::Instance().Log("[QB] Loaded %d questions", (int)m_questions.size());
    return true;
}

std::vector<Question> QuestionBank::GetRandomQuestions(int count) const {
    std::vector<Question> result;

    if (m_questions.empty()) return result;

    std::vector<int> indices(m_questions.size());
    for (size_t i = 0; i < indices.size(); i++) indices[i] = (int)i;

    std::random_device rd;
    std::mt19937 gen(rd());
    std::shuffle(indices.begin(), indices.end(), gen);

    int n = std::min(count, (int)indices.size());
    for (int i = 0; i < n; i++) {
        Question q = m_questions[indices[i]];
        q.answer[0] = '\0';
        result.push_back(q);
    }

    return result;
}

std::vector<Question> QuestionBank::GetRandomQuestionsWithAnswers(int count) const {
    std::vector<Question> result;

    if (m_questions.empty()) return result;

    std::vector<int> indices(m_questions.size());
    for (size_t i = 0; i < indices.size(); i++) indices[i] = (int)i;

    std::random_device rd;
    std::mt19937 gen(rd());
    std::shuffle(indices.begin(), indices.end(), gen);

    int n = std::min(count, (int)indices.size());
    for (int i = 0; i < n; i++) {
        result.push_back(m_questions[indices[i]]);
    }

    return result;
}

const Question* QuestionBank::GetQuestionById(int id) const {
    auto it = m_idIndex.find(id);
    if (it != m_idIndex.end()) {
        return &m_questions[it->second];
    }
    return nullptr;
}
