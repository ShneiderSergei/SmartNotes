#include "Note.hpp"

std::string Note::GetSearchText() const {
    return title + "\n" + content;
}
