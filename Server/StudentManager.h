#pragma once
#include "Defines.h"

class StudentManager {
public:
    bool LoadFromFile(const char* filePath);

    // Returns login status; fills outName with student name on success
    WORD ValidateLogin(const char* id, const char* password, char* outName);

private:
    std::map<std::string, Student> m_students;
};
