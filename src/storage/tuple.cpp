#include "storage/tuple.h"
#include <sstream>
#include <cstring>

namespace minidb {

Tuple::Tuple(const char* data, const Schema& schema) {
    DeserializeFrom(data, schema);
}

void Tuple::SerializeTo(char* dest, const Schema& schema) const {
    size_t offset = 0;
    
    for (ColumnID i = 0; i < schema.GetColumnCount(); ++i) {
        size_t written = values_[i].SerializeTo(dest + offset);
        offset += written;
    }
}

void Tuple::DeserializeFrom(const char* src, const Schema& schema) {
    values_.clear();
    values_.reserve(schema.GetColumnCount());
    
    size_t offset = 0;
    
    for (ColumnID i = 0; i < schema.GetColumnCount(); ++i) {
        Value val;
        size_t read = val.DeserializeFrom(src + offset, schema.GetColumn(i).type);
        values_.push_back(std::move(val));
        offset += read;
    }
}

size_t Tuple::GetSerializedSize(const Schema& schema) const {
    size_t size = 0;
    
    for (ColumnID i = 0; i < schema.GetColumnCount(); ++i) {
        // NULL marker + data
        size += 1;  // NULL marker
        
        if (!values_[i].IsNull()) {
            const auto& col = schema.GetColumn(i);
            switch (col.type) {
                case DataType::INTEGER: size += 4; break;
                case DataType::BIGINT: size += 8; break;
                case DataType::FLOAT: size += 4; break;
                case DataType::DOUBLE: size += 8; break;
                case DataType::BOOLEAN: size += 1; break;
                case DataType::VARCHAR:
                case DataType::CHAR:
                    size += 4 + values_[i].GetString().size();
                    break;
                default: break;
            }
        }
    }
    
    return size;
}

std::string Tuple::ToString(const Schema& schema) const {
    std::ostringstream oss;
    oss << "(";
    
    for (size_t i = 0; i < values_.size(); ++i) {
        if (i > 0) oss << ", ";
        oss << values_[i].ToString();
    }
    
    oss << ")";
    return oss.str();
}

}  // namespace minidb
