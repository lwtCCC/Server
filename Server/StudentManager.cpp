#include "StudentManager.h"
#include "Protocol.h"
#include "Logger.h"
#include <cstring>

bool StudentManager::LoadFromFile(const char* filePath) {
    FILE* f = nullptr;
    fopen_s(&f, filePath, "rb");
    if (!f) {
        Logger::Instance().Log("[SM] Cannot open file: %s", filePath);
        return false;
    }

    m_students.clear();

    char line[256];
    while (fgets(line, sizeof(line), f)) {
        size_t len = strlen(line);
        while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r'))
            line[--len] = '\0';
        if (len == 0) continue;

        auto fields = SplitString(line, '|');
        if (fields.size() < 3) continue;

        Student s;
        strncpy_s(s.id,       fields[0].c_str(), sizeof(s.id) - 1);
        strncpy_s(s.name,     fields[1].c_str(), sizeof(s.name) - 1);
        strncpy_s(s.password, fields[2].c_str(), sizeof(s.password) - 1);

        m_students[s.id] = s;
    }

    fclose(f);
    Logger::Instance().Log("[SM] Loaded %d students", (int)m_students.size());
    for (const auto& kv : m_students) {
        Logger::Instance().Log("[SM]   ID='%s' Name='%s' Pwd='%s'",
                               kv.second.id, kv.second.name, kv.second.password);
    }
    return true;
}

WORD StudentManager::ValidateLogin(const char* id, const char* password, char* outName) {
    Logger::Instance().Log("[SM] Validating ID='%s' Pwd='%s'", id, password);
    auto it = m_students.find(id);
    if (it == m_students.end()) {
        Logger::Instance().Log("[SM] ID not found in map (map size=%d)", (int)m_students.size());
        return LOGIN_BAD_ID;
    }
    if (strcmp(it->second.password, password) != 0) {
        return LOGIN_BAD_PASSWORD;
    }
    strncpy_s(outName, 64, it->second.name, _TRUNCATE);
    return LOGIN_OK;
}
