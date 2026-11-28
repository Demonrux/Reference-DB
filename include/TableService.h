#pragma once

#include "DirectFileTable.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

class TableService {
public:
    static void createFile(const std::string& path, std::vector<Field> fields);

    explicit TableService(const std::string& path);

    const std::vector<Field>& fields() const noexcept;
    std::uint64_t rowCount() const noexcept;

    std::optional<Record> getRecord(std::uint64_t index);
    void addRecord(const Record& record);
    void updateField(std::uint64_t rowIndex, std::size_t fieldIndex, const std::string& value);
    void deleteRecord(std::uint64_t rowIndex);

    std::vector<std::uint64_t> findRecursive(std::size_t fieldIndex, const std::string& value);

private:
    DirectFileTable table_;

    void findRecursiveImpl(std::size_t fieldIndex, const std::string& normalizedValue, std::uint64_t rowIndex, std::vector<std::uint64_t>& result);
};
