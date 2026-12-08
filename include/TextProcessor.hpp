#pragma once

#include <string>
#include <vector>

class TextProcessor {
public:
    std::vector<std::string> Tokenize(const std::string& iText) const;
    std::string NormalizeLabel(const std::string& iText) const;
    static std::string Trim(const std::string& iText);
    static bool IsValidUtf8(const std::string& iText);
};
