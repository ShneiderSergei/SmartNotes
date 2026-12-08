#pragma once

#include <cstdint>
#include <string>
#include <vector>

using NoteId = std::int64_t;

struct Note {
    NoteId id = 0;
    std::string title;
    std::string content;
    std::string category;
    std::vector<std::string> tags;
    std::string createdAt;
    std::string updatedAt;

    std::string GetSearchText() const;
};

struct NoteData {
    std::string title;
    std::string content;
    std::string category;
    std::vector<std::string> tags;
};

struct NoteCollection {
    NoteId nextId = 1;
    std::vector<Note> notes;
};
