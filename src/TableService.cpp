#include "TableService.h"

#include <cmath>
#include <iomanip>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace {
std::string normalizeValue(FieldType type, const std::string& value) {
    if (type == FieldType::Text) {
        return value;
    }

    std::size_t used = 0;

    if (type == FieldType::Integer) {
        const auto number = std::stoll(value, &used);
        if (used != value.size()) {
            throw std::invalid_argument("Ожидалось целое число.");
        }
        return std::to_string(number);
    }

    const double number = std::stod(value, &used);
    if (used != value.size() || !std::isfinite(number)) {
        throw std::invalid_argument("Ожидалось конечное вещественное число.");
    }

    std::ostringstream result;
    result << std::setprecision(std::numeric_limits<double>::max_digits10) << number;
    return result.str();
}
}

void TableService::createFile(const std::string& path, std::vector<Field> fields) {
    DirectFileTable::create(path, std::move(fields));
}

TableService::TableService(const std::string& path) : table_(path) {}

const std::vector<Field>& TableService::fields() const noexcept {
    return table_.fields();
}

std::uint64_t TableService::rowCount() const noexcept {
    return table_.rowCount();
}

std::optional<Record> TableService::getRecord(std::uint64_t index) {
    return table_.readRecord(index);
}

void TableService::addRecord(const Record& record) {
    table_.appendRecord(record);
}

void TableService::updateField(std::uint64_t rowIndex,std::size_t fieldIndex, const std::string& value) {
    if (fieldIndex >= fields().size()) {
        throw std::out_of_range("Такого поля нет.");
    }

    auto record = table_.readRecord(rowIndex);
    if (!record) {
        throw std::runtime_error("Нельзя изменить удалённую запись.");
    }

    (*record)[fieldIndex] = value;
    table_.updateRecord(rowIndex, *record);
}

void TableService::deleteRecord(std::uint64_t rowIndex) {
    table_.eraseRecord(rowIndex);
}

std::vector<std::uint64_t> TableService::findRecursive(
    std::size_t fieldIndex, const std::string& value) {
    if (fieldIndex >= fields().size()) {
        throw std::out_of_range("Такого поля нет.");
    }

    const auto normalized = normalizeValue(fields()[fieldIndex].type, value);

    std::vector<std::uint64_t> result;
    findRecursiveImpl(fieldIndex, normalized, 0, result);
    return result;
}

void TableService::findRecursiveImpl(
    std::size_t fieldIndex,
    const std::string& normalizedValue,
    std::uint64_t rowIndex,
    std::vector<std::uint64_t>& result) {
    if (rowIndex >= rowCount()) {
        return;
    }

    const auto record = table_.readRecord(rowIndex);
    if (record && normalizeValue(fields()[fieldIndex].type, (*record)[fieldIndex]) == normalizedValue) {
        result.push_back(rowIndex);
    }

    findRecursiveImpl(fieldIndex, normalizedValue, rowIndex + 1, result);
}
