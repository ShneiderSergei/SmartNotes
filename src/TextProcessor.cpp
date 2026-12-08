#include "TextProcessor.hpp"
#include <cstdint>

namespace {
bool DecodeNext(const std::string& iText, std::size_t& ioPosition, std::uint32_t& oCodePoint) {
    const auto first = static_cast<unsigned char>(iText[ioPosition++]);
    if (first < 0x80) {
        oCodePoint = first;
        return true;
    }
    unsigned length = 0;
    std::uint32_t minimum = 0;
    if (first >= 0xC2 && first <= 0xDF) {
        length = 2; minimum = 0x80; oCodePoint = first & 0x1F;
    } else if (first >= 0xE0 && first <= 0xEF) {
        length = 3; minimum = 0x800; oCodePoint = first & 0x0F;
    } else if (first >= 0xF0 && first <= 0xF4) {
        length = 4; minimum = 0x10000; oCodePoint = first & 0x07;
    } else {
        oCodePoint = 0xFFFD;
        return false;
    }
    if (iText.size() - ioPosition < length - 1) {
        oCodePoint = 0xFFFD;
        return false;
    }
    for (unsigned offset = 0; offset < length - 1; ++offset) {
        const auto byte = static_cast<unsigned char>(iText[ioPosition + offset]);
        if ((byte & 0xC0) != 0x80) {
            oCodePoint = 0xFFFD;
            return false;
        }
        oCodePoint = (oCodePoint << 6) | (byte & 0x3F);
    }
    ioPosition += length - 1;
    if (oCodePoint < minimum || oCodePoint > 0x10FFFF ||
        (oCodePoint >= 0xD800 && oCodePoint <= 0xDFFF)) {
        oCodePoint = 0xFFFD;
        return false;
    }
    return true;
}

std::uint32_t LowerCodePoint(std::uint32_t iCodePoint) {
    if (iCodePoint >= 'A' && iCodePoint <= 'Z') return iCodePoint + 32;
    if (iCodePoint >= 0x0410 && iCodePoint <= 0x042F) return iCodePoint + 32;
    if (iCodePoint >= 0x0400 && iCodePoint <= 0x040F) return iCodePoint + 80;
    return iCodePoint;
}

void AppendUtf8(std::string& ioText, std::uint32_t iCodePoint) {
    if (iCodePoint <= 0x7F) {
        ioText += static_cast<char>(iCodePoint);
    } else if (iCodePoint <= 0x7FF) {
        ioText += static_cast<char>(0xC0 | (iCodePoint >> 6));
        ioText += static_cast<char>(0x80 | (iCodePoint & 0x3F));
    } else if (iCodePoint <= 0xFFFF) {
        ioText += static_cast<char>(0xE0 | (iCodePoint >> 12));
        ioText += static_cast<char>(0x80 | ((iCodePoint >> 6) & 0x3F));
        ioText += static_cast<char>(0x80 | (iCodePoint & 0x3F));
    } else {
        ioText += static_cast<char>(0xF0 | (iCodePoint >> 18));
        ioText += static_cast<char>(0x80 | ((iCodePoint >> 12) & 0x3F));
        ioText += static_cast<char>(0x80 | ((iCodePoint >> 6) & 0x3F));
        ioText += static_cast<char>(0x80 | (iCodePoint & 0x3F));
    }
}

bool IsWordCharacter(std::uint32_t iCodePoint) {
    return (iCodePoint >= 'a' && iCodePoint <= 'z') ||
           (iCodePoint >= '0' && iCodePoint <= '9') ||
           (iCodePoint >= 0x0400 && iCodePoint <= 0x045F);
}
}

std::vector<std::string> TextProcessor::Tokenize(const std::string& iText) const {
    std::vector<std::string> tokens;
    std::string word;
    std::size_t position = 0;
    while (position < iText.size()) {
        std::uint32_t codePoint = 0;
        const bool valid = DecodeNext(iText, position, codePoint);
        codePoint = LowerCodePoint(codePoint);
        if (valid && IsWordCharacter(codePoint)) {
            AppendUtf8(word, codePoint);
        } else if (!word.empty()) {
            tokens.push_back(std::move(word));
            word.clear();
        }
    }
    if (!word.empty()) tokens.push_back(std::move(word));
    return tokens;
}

std::string TextProcessor::NormalizeLabel(const std::string& iText) const {
    const auto trimmed = Trim(iText);
    std::string result;
    std::size_t position = 0;
    while (position < trimmed.size()) {
        std::uint32_t codePoint = 0;
        DecodeNext(trimmed, position, codePoint);
        AppendUtf8(result, LowerCodePoint(codePoint));
    }
    return result;
}

std::string TextProcessor::Trim(const std::string& iText) {
    const auto first = iText.find_first_not_of(" \t\r\n\v\f");
    if (first == std::string::npos) return {};
    return iText.substr(first, iText.find_last_not_of(" \t\r\n\v\f") - first + 1);
}

bool TextProcessor::IsValidUtf8(const std::string& iText) {
    std::size_t position = 0;
    while (position < iText.size()) {
        std::uint32_t codePoint = 0;
        if (!DecodeNext(iText, position, codePoint)) return false;
    }
    return true;
}
