#pragma once
#include "Defines.h"

class QuestionBank {
public:
    bool LoadFromFile(const char* filePath);

    // Get random questions (without correct answers)
    std::vector<Question> GetRandomQuestions(int count) const;

    // Get random questions with correct answers (for training mode)
    std::vector<Question> GetRandomQuestionsWithAnswers(int count) const;

    // Get question by ID (with answer, for grading)
    const Question* GetQuestionById(int id) const;

    int GetTotalCount() const { return (int)m_questions.size(); }

private:
    std::vector<Question> m_questions;
    std::map<int, int>    m_idIndex;
};
