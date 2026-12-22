#include "LogFormatters.hpp"
#include <iomanip>
#include <sstream>
#include <stdexcept>

std::string TextFormatter::format(const LogEvent& event) const {
    std::ostringstream oss;
    oss << "[" << event.timestamp << "] [" << toString(event.level) << "] ["
        << event.source << "] " << event.message;
    return oss.str();
}

std::string JsonFormatter::escapeJson(const std::string& input) {
    std::ostringstream oss;
    for (unsigned char c : input) {
        switch (c) {
            case '"':  oss << "\\\""; break;
            case '\\': oss << "\\\\"; break;
            case '\b': oss << "\\b";  break;
            case '\f': oss << "\\f";  break;
            case '\n': oss << "\\n";  break;
            case '\r': oss << "\\r";  break;
            case '\t': oss << "\\t";  break;
            default:
                if (c < 0x20) {
                    oss << "\\u" << std::hex << std::setw(4) << std::setfill('0')
                        << static_cast<int>(c) << std::dec;
                } else {
                    oss << static_cast<char>(c);
                }
                break;
        }
    }
    return oss.str();
}

std::string JsonFormatter::format(const LogEvent& event) const {
    std::ostringstream oss;
    oss << "{\"timestamp\":\"" << escapeJson(event.timestamp)
        << "\",\"level\":\"" << escapeJson(toString(event.level))
        << "\",\"source\":\"" << escapeJson(event.source)
        << "\",\"message\":\"" << escapeJson(event.message) << "\"}";
    return oss.str();
}

std::string CsvFormatter::sanitizeCsvField(const std::string& input) {
    std::string out;
    out.reserve(input.size());
    for (char c : input) {
        if (c == ';' || c == '\n' || c == '\r') {
            out.push_back(' ');
        } else {
            out.push_back(c);
        }
    }
    return out;
}

std::string CsvFormatter::format(const LogEvent& event) const {
    std::ostringstream oss;
    oss << sanitizeCsvField(event.timestamp) << ";"
        << sanitizeCsvField(toString(event.level)) << ";"
        << sanitizeCsvField(event.source) << ";"
        << sanitizeCsvField(event.message);
    return oss.str();
}

std::unique_ptr<ILogFormatter> createFormatter(const std::string& type) {
    if (type == "text") {
        return std::make_unique<TextFormatter>();
    }
    if (type == "json") {
        return std::make_unique<JsonFormatter>();
    }
    if (type == "csv") {
        return std::make_unique<CsvFormatter>();
    }
    throw std::invalid_argument("Unknown log format: " + type + " (supported: text, json, csv)");
}
