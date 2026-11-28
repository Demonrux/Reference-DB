#pragma once

#include "Field.h"

#include <cstdint>
#include <fstream>
#include <optional>
#include <string>
#include <vector>

class DirectFileTable {
public:
    static void create(const std::string& path, std::vector<Field> fields);

    explicit DirectFileTable(const std::string& path);

    DirectFileTable(const DirectFileTable&) = delete;
    DirectFileTable& operator=(const DirectFileTable&) = delete;

    const std::vector<Field>& fields() const noexcept;
    std::uint64_t rowCount() const noexcept;

    std::optional<Record> readRecord(std::uint64_t index);
    void appendRecord(const Record& record);
    void updateRecord(std::uint64_t index, const Record& record);
    void eraseRecord(std::uint64_t index);

private:
    std::string path_;
    std::fstream file_;
    std::vector<Field> fields_;
    std::uint64_t rowCount_ = 0;
    std::uint64_t dataOffset_ = 0;
    std::uint32_t recordSize_ = 0;

    std::vector<char> encodeRecord(const Record& record) const;
    Record decodeRecord(const std::vector<char>& bytes) const;
    std::vector<char> readRaw(std::uint64_t index);
    void writeRaw(std::uint64_t index, const std::vector<char>& bytes);
    void saveRowCount();
};
