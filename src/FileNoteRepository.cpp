#include "FileNoteRepository.hpp"
#include "TextProcessor.hpp"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <fstream>
#include <limits>
#include <random>
#include <stdexcept>
#include <unordered_set>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace {
using Json = nlohmann::json;

NoteId ReadPositiveId(const Json& iValue) {
    if ((!iValue.is_number_integer() && !iValue.is_number_unsigned()) ||
        (iValue.is_number_unsigned() && iValue.get<std::uint64_t>() >
             static_cast<std::uint64_t>(std::numeric_limits<NoteId>::max()))) {
        throw std::runtime_error("ID должен быть положительным целым числом допустимого диапазона.");
    }
    const auto value = iValue.get<NoteId>();
    if (value <= 0) throw std::runtime_error("ID должен быть положительным.");
    return value;
}

std::string ReadString(const Json& iObject, const char* iName) {
    const auto value = iObject.at(iName).get<std::string>();
    if (!TextProcessor::IsValidUtf8(value)) throw std::runtime_error("Некорректная кодировка UTF-8.");
    return value;
}

bool IsTimestamp(const std::string& iValue) {
    if (iValue.size() != 19) return false;
    for (std::size_t index = 0; index < iValue.size(); ++index) {
        if (index == 4 || index == 7) { if (iValue[index] != '-') return false; }
        else if (index == 10) { if (iValue[index] != ' ') return false; }
        else if (index == 13 || index == 16) { if (iValue[index] != ':') return false; }
        else if (iValue[index] < '0' || iValue[index] > '9') return false;
    }
    return true;
}

#ifdef _WIN32
class FileHandle {
public:
    explicit FileHandle(HANDLE iHandle) : _handle(iHandle) {}
    ~FileHandle() { if (_handle != INVALID_HANDLE_VALUE) CloseHandle(_handle); }
    FileHandle(const FileHandle&) = delete;
    FileHandle& operator=(const FileHandle&) = delete;
    HANDLE GetHandle() const { return _handle; }
    bool Close() {
        const HANDLE handle = _handle;
        _handle = INVALID_HANDLE_VALUE;
        return CloseHandle(handle) != 0;
    }
private:
    HANDLE _handle;
};
#endif
}

FileNoteRepository::FileNoteRepository(std::filesystem::path iPath) : _path(std::move(iPath)) {}

NoteCollection FileNoteRepository::LoadNotes() {
    try {
        if (!std::filesystem::exists(_path)) {
            NoteCollection empty;
            SaveNotes(empty);
            return empty;
        }
        std::ifstream input(_path, std::ios::binary);
        if (!input) throw std::runtime_error("Не удалось открыть файл для чтения.");
        const Json root = Json::parse(input);
        if (input.bad()) throw std::runtime_error("Ошибка чтения файла.");
        NoteCollection collection;
        collection.nextId = ReadPositiveId(root.at("nextId"));
        const auto& notes = root.at("notes");
        if (!notes.is_array()) throw std::runtime_error("Поле notes должно быть массивом.");
        std::unordered_set<NoteId> ids;
        for (const auto& item : notes) {
            Note note;
            note.id = ReadPositiveId(item.at("id"));
            if (!ids.insert(note.id).second) throw std::runtime_error("Обнаружены повторяющиеся ID.");
            if (note.id >= collection.nextId) throw std::runtime_error("Поле nextId должно быть больше всех ID.");
            note.title = ReadString(item, "title");
            note.content = ReadString(item, "content");
            note.category = ReadString(item, "category");
            note.createdAt = ReadString(item, "createdAt");
            note.updatedAt = ReadString(item, "updatedAt");
            if (TextProcessor::Trim(note.title).empty()) throw std::runtime_error("Заголовок заметки пуст.");
            if (!IsTimestamp(note.createdAt) || !IsTimestamp(note.updatedAt)) {
                throw std::runtime_error("Неверный формат даты. Требуется ГГГГ-ММ-ДД ЧЧ:ММ:СС.");
            }
            const auto& tags = item.at("tags");
            if (!tags.is_array()) throw std::runtime_error("Поле tags должно быть массивом строк.");
            for (const auto& tag : tags) note.tags.push_back(tag.get<std::string>());
            collection.notes.push_back(std::move(note));
        }
        return collection;
    } catch (const nlohmann::json::exception&) {
        throw std::runtime_error("Не удалось загрузить «" + _path.u8string() +
            "»: повреждён JSON, отсутствует обязательное поле или неверен его тип. Файл не изменён.");
    } catch (const std::filesystem::filesystem_error&) {
        throw std::runtime_error("Не удалось получить доступ к хранилищу «" + _path.u8string() + "».");
    } catch (const std::runtime_error& iError) {
        throw std::runtime_error("Ошибка хранилища «" + _path.u8string() + "»: " + iError.what());
    }
}

void FileNoteRepository::SaveNotes(const NoteCollection& iCollection) {
    std::filesystem::path temporaryPath;
    bool ownsTemporary = false;
    try {
        Json root;
        root["nextId"] = iCollection.nextId;
        root["notes"] = Json::array();
        for (const auto& note : iCollection.notes) {
            root["notes"].push_back({{"id", note.id}, {"title", note.title}, {"content", note.content},
                {"category", note.category}, {"tags", note.tags},
                {"createdAt", note.createdAt}, {"updatedAt", note.updatedAt}});
        }
        const std::string serialized = root.dump(2) + "\n";
        if (!_path.parent_path().empty()) std::filesystem::create_directories(_path.parent_path());
        std::random_device random;
        temporaryPath = _path;
        temporaryPath += ".tmp." + std::to_string(random()) + "." + std::to_string(random());
#ifdef _WIN32
        FileHandle output(CreateFileW(temporaryPath.c_str(), GENERIC_WRITE, 0, nullptr,
                                      CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr));
        if (output.GetHandle() == INVALID_HANDLE_VALUE) {
            throw std::runtime_error("Не удалось создать временный файл. Изменения не сохранены.");
        }
        ownsTemporary = true;
        std::size_t position = 0;
        while (position < serialized.size()) {
            const auto chunk = static_cast<DWORD>(std::min<std::size_t>(serialized.size() - position, 1U << 20));
            DWORD written = 0;
            if (!WriteFile(output.GetHandle(), serialized.data() + position, chunk, &written, nullptr) || written == 0) {
                throw std::runtime_error("Не удалось записать данные. Исходный файл сохранён.");
            }
            position += written;
        }
        if (!FlushFileBuffers(output.GetHandle()) || !output.Close()) {
            throw std::runtime_error("Не удалось завершить запись. Исходный файл сохранён.");
        }
        if (!MoveFileExW(temporaryPath.c_str(), _path.c_str(),
                         MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
            throw std::runtime_error("Не удалось заменить основной файл. Изменения не сохранены.");
        }
#else
        if (std::filesystem::exists(temporaryPath)) throw std::runtime_error("Временный файл уже существует.");
        std::ofstream output(temporaryPath, std::ios::binary | std::ios::trunc);
        if (!output) throw std::runtime_error("Не удалось создать временный файл.");
        ownsTemporary = true;
        output.write(serialized.data(), static_cast<std::streamsize>(serialized.size()));
        output.flush();
        if (!output) throw std::runtime_error("Ошибка записи. Исходный файл сохранён.");
        output.close();
        if (!output) throw std::runtime_error("Ошибка закрытия файла. Исходный файл сохранён.");
        std::filesystem::rename(temporaryPath, _path);
#endif
        ownsTemporary = false;
    } catch (...) {
        if (ownsTemporary) {
            std::error_code error;
            std::filesystem::remove(temporaryPath, error);
        }
        throw std::runtime_error("Не удалось сохранить заметки в «" + _path.u8string() +
            "». Проверьте права, свободное место и доступ к файлу. Изменение отменено.");
    }
}
