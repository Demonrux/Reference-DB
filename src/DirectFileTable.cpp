#include "DirectFileTable.h"

#include <cmath>
#include <cstring>
#include <filesystem>
#include <limits>
#include <set>
#include <stdexcept>

namespace {
constexpr char kMagic[] = "REFDB001";
constexpr std::uint32_t kVersion = 1;
constexpr std::uint64_t kRowCountOffset = 20;
constexpr std::uint32_t kNumberSize = 8;
constexpr std::uint32_t kMaxFields = 64;
constexpr std::uint32_t kMaxTextWidth = 4096;

template <typename T>
void writePod(std::ostream& out, const T& value) {
    out.write(reinterpret_cast<const char*>(&value), sizeof(T));
    if (!out) {
        throw std::runtime_error("Не удалось записать файл.");
    }
}

template <typename T>
T readPod(std::istream& in) {
    T value{};
    in.read(reinterpret_cast<char*>(&value), sizeof(T));
    if (!in) {
        throw std::runtime_error("Файл повреждён или имеет неверный формат.");
    }
    return value;
}

void readExact(std::istream& in, char* buffer, std::size_t size) {
    in.read(buffer, static_cast<std::streamsize>(size));
    if (!in) {
        throw std::runtime_error("Файл повреждён или имеет неверный формат.");
    }
}

std::int64_t parseInteger(const std::string& text) {
    std::size_t used = 0;
    const auto value = std::stoll(text, &used);

    if (used != text.size()) {
        throw std::invalid_argument("Ожидалось целое число.");
    }

    return static_cast<std::int64_t>(value);
}

double parseReal(const std::string& text) {
    std::size_t used = 0;
    const double value = std::stod(text, &used);

    if (used != text.size() || !std::isfinite(value)) {
        throw std::invalid_argument("Ожидалось конечное вещественное число.");
    }

    return value;
}

void validateFields(std::vector<Field>& fields) {
    if (fields.empty() || fields.size() > kMaxFields) {
        throw std::invalid_argument("Количество полей должно быть от 1 до 64.");
    }

    std::set<std::string> names;

    for (Field& field : fields) {
        if (field.name.empty() ||
            field.name.size() > std::numeric_limits<std::uint16_t>::max()) {
            throw std::invalid_argument("Имя поля пустое или слишком длинное.");
        }

        if (!names.insert(field.name).second) {
            throw std::invalid_argument("Имена полей должны быть уникальными.");
        }

        if (field.type == FieldType::Text) {
            if (field.width == 0 || field.width > kMaxTextWidth) {
                throw std::invalid_argument(
                    "Длина строки должна быть от 1 до 4096 байт.");
            }
        } else if (field.type == FieldType::Integer ||
                   field.type == FieldType::Real) {
            field.width = 0;
        } else {
            throw std::invalid_argument("Неизвестный тип поля.");
        }
    }
}

std::uint32_t calculateRecordSize(const std::vector<Field>& fields) {
    std::uint64_t size = 1;

    for (const Field& field : fields) {
        size += field.type == FieldType::Text ? field.width : kNumberSize;
    }

    if (size > std::numeric_limits<std::uint32_t>::max()) {
        throw std::invalid_argument("Слишком большой размер записи.");
    }

    return static_cast<std::uint32_t>(size);
}
}

void DirectFileTable::create(const std::string& path, std::vector<Field> fields) {
    if (std::filesystem::exists(path)) {
        throw std::runtime_error("Файл уже существует: " + path);
    }

    validateFields(fields);
    const auto recordSize = calculateRecordSize(fields);

    std::ofstream out(path, std::ios::binary);
    if (!out) {
        throw std::runtime_error("Не удалось создать файл: " + path);
    }

    out.write(kMagic, sizeof(kMagic) - 1);
    writePod(out, kVersion);
    writePod(out, static_cast<std::uint32_t>(fields.size()));
    writePod(out, recordSize);
    writePod(out, static_cast<std::uint64_t>(0));

    for (const Field& field : fields) {
        const auto nameSize = static_cast<std::uint16_t>(field.name.size());

        writePod(out, nameSize);
        out.write(field.name.data(), static_cast<std::streamsize>(nameSize));
        writePod(out, static_cast<std::uint8_t>(field.type));
        writePod(out, field.width);
    }

    out.flush();
    if (!out) {
        throw std::runtime_error("Не удалось сохранить файл таблицы.");
    }
}

DirectFileTable::DirectFileTable(const std::string& path) : path_(path) {
    std::ifstream in(path_, std::ios::binary);
    if (!in) {
        throw std::runtime_error("Не удалось открыть файл: " + path_);
    }

    char magic[sizeof(kMagic) - 1]{};
    readExact(in, magic, sizeof(magic));

    if (std::memcmp(magic, kMagic, sizeof(magic)) != 0) {
        throw std::runtime_error("Это не файл справочной таблицы.");
    }

    if (readPod<std::uint32_t>(in) != kVersion) {
        throw std::runtime_error("Версия файла таблицы не поддерживается.");
    }

    const auto fieldCount = readPod<std::uint32_t>(in);
    recordSize_ = readPod<std::uint32_t>(in);
    rowCount_ = readPod<std::uint64_t>(in);

    if (fieldCount == 0 || fieldCount > kMaxFields) {
        throw std::runtime_error("В файле неверное количество полей.");
    }

    for (std::uint32_t i = 0; i < fieldCount; ++i) {
        const auto nameSize = readPod<std::uint16_t>(in);
        if (nameSize == 0) {
            throw std::runtime_error("В файле обнаружено пустое имя поля.");
        }

        std::string name(nameSize, '\0');
        readExact(in, &name[0], nameSize);

        const auto typeValue = readPod<std::uint8_t>(in);
        const auto width = readPod<std::uint32_t>(in);

        if (typeValue < static_cast<std::uint8_t>(FieldType::Integer) ||
            typeValue > static_cast<std::uint8_t>(FieldType::Text)) {
            throw std::runtime_error("В файле неизвестный тип поля.");
        }

        fields_.push_back(
            Field{name, static_cast<FieldType>(typeValue), width});
    }

    const auto dataPosition = in.tellg();
    if (dataPosition == std::streampos(-1)) {
        throw std::runtime_error("Не удалось прочитать заголовок файла.");
    }
    dataOffset_ = static_cast<std::uint64_t>(dataPosition);

    try {
        validateFields(fields_);
    } catch (const std::exception&) {
        throw std::runtime_error("Описание полей в файле повреждено.");
    }

    if (recordSize_ != calculateRecordSize(fields_)) {
        throw std::runtime_error("Некорректный размер записи в файле.");
    }

    const auto fileSize =
        static_cast<std::uint64_t>(std::filesystem::file_size(path_));

    if (fileSize < dataOffset_ ||
        rowCount_ > (fileSize - dataOffset_) / recordSize_) {
        throw std::runtime_error("Файл содержит неполные записи.");
    }

    file_.open(path_, std::ios::binary | std::ios::in | std::ios::out);
    if (!file_) {
        throw std::runtime_error("Не удалось открыть файл для чтения и записи.");
    }
}

const std::vector<Field>& DirectFileTable::fields() const noexcept {
    return fields_;
}

std::uint64_t DirectFileTable::rowCount() const noexcept {
    return rowCount_;
}

std::vector<char> DirectFileTable::encodeRecord(const Record& record) const {
    if (record.size() != fields_.size()) {
        throw std::invalid_argument("Передано неверное количество значений.");
    }

    std::vector<char> bytes(recordSize_, 0);
    bytes[0] = 1;
    std::size_t offset = 1;

    for (std::size_t i = 0; i < fields_.size(); ++i) {
        const Field& field = fields_[i];

        if (field.type == FieldType::Integer) {
            const auto number = parseInteger(record[i]);
            std::memcpy(bytes.data() + offset, &number, sizeof(number));
            offset += sizeof(number);
        } else if (field.type == FieldType::Real) {
            const double number = parseReal(record[i]);
            std::memcpy(bytes.data() + offset, &number, sizeof(number));
            offset += sizeof(number);
        } else {
            if (record[i].size() > field.width) {
                throw std::invalid_argument(
                    "Значение поля \"" + field.name + "\" длиннее " +
                    std::to_string(field.width) + " байт.");
            }

            std::memcpy(bytes.data() + offset,
                        record[i].data(),
                        record[i].size());
            offset += field.width;
        }
    }

    return bytes;
}

Record DirectFileTable::decodeRecord(const std::vector<char>& bytes) const {
    Record record;
    std::size_t offset = 1;

    for (const Field& field : fields_) {
        if (field.type == FieldType::Integer) {
            std::int64_t number{};
            std::memcpy(&number, bytes.data() + offset, sizeof(number));
            record.push_back(std::to_string(number));
            offset += sizeof(number);
        } else if (field.type == FieldType::Real) {
            double number{};
            std::memcpy(&number, bytes.data() + offset, sizeof(number));

            std::ostringstream value;
            value << std::setprecision(
                std::numeric_limits<double>::max_digits10)
                  << number;
            record.push_back(value.str());
            offset += sizeof(number);
        } else {
            std::size_t length = 0;
            while (length < field.width && bytes[offset + length] != '\0') {
                ++length;
            }
            record.emplace_back(bytes.data() + offset, length);
            offset += field.width;
        }
    }

    return record;
}

std::vector<char> DirectFileTable::readRaw(std::uint64_t index) {
    if (index >= rowCount_) {
        throw std::out_of_range("Такой записи нет.");
    }

    const auto offset =
        dataOffset_ + index * static_cast<std::uint64_t>(recordSize_);

    file_.clear();
    file_.seekg(static_cast<std::streamoff>(offset));

    std::vector<char> bytes(recordSize_);
    readExact(file_, bytes.data(), bytes.size());
    return bytes;
}

void DirectFileTable::writeRaw(std::uint64_t index, const std::vector<char>& bytes) {
    if (bytes.size() != recordSize_) {
        throw std::invalid_argument("Неверный размер записи.");
    }

    const auto offset =
        dataOffset_ + index * static_cast<std::uint64_t>(recordSize_);

    file_.clear();
    file_.seekp(static_cast<std::streamoff>(offset));
    file_.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    file_.flush();

    if (!file_) {
        throw std::runtime_error("Не удалось записать запись в файл.");
    }
}

void DirectFileTable::saveRowCount() {
    file_.clear();
    file_.seekp(static_cast<std::streamoff>(kRowCountOffset));
    writePod(file_, rowCount_);
    file_.flush();

    if (!file_) {
        throw std::runtime_error("Не удалось обновить заголовок файла.");
    }
}

std::optional<Record> DirectFileTable::readRecord(std::uint64_t index) {
    const auto bytes = readRaw(index);

    if (bytes[0] == 0) {
        return std::nullopt;
    }
    if (bytes[0] != 1) {
        throw std::runtime_error("Повреждён признак активности записи.");
    }

    return decodeRecord(bytes);
}

void DirectFileTable::appendRecord(const Record& record) {
    if (rowCount_ == std::numeric_limits<std::uint64_t>::max()) {
        throw std::runtime_error("Достигнут предел количества записей.");
    }

    const auto bytes = encodeRecord(record);
    writeRaw(rowCount_, bytes);
    ++rowCount_;
    saveRowCount();
}

void DirectFileTable::updateRecord(std::uint64_t index, const Record& record) {
    const auto current = readRaw(index);
    if (current[0] != 1) {
        throw std::runtime_error("Нельзя изменить удалённую запись.");
    }

    writeRaw(index, encodeRecord(record));
}

void DirectFileTable::eraseRecord(std::uint64_t index) {
    auto bytes = readRaw(index);

    if (bytes[0] != 1) {
        throw std::runtime_error("Запись уже удалена или повреждена.");
    }

    bytes[0] = 0;
    writeRaw(index, bytes);
}
