#pragma once
#include <memory>
#include <ostream>
#include <sstream>
#include <string>

enum class LogLevel {
    INFO,
    WARNING,
    ERROR,
    ALERT
};

std::string toString(LogLevel level);

struct LogEvent {
    std::string timestamp;
    LogLevel level;
    std::string source;
    std::string message;

    LogEvent(LogLevel lvl, std::string src, std::string msg, std::string ts = "");

    static std::string getCurrentTimestamp();
};

std::ostream& operator<<(std::ostream& os, const LogEvent& event);

// Паттерн «Адаптер»: единый интерфейс форматирования событий логирования
class ILogFormatter {
public:
    virtual ~ILogFormatter() = default;
    virtual std::string name() const = 0;
    virtual std::string format(const LogEvent& event) const = 0;
};

// Базовый интерфейс всех логгеров (включая LoggingProxy)
class ILogger {
public:
    virtual ~ILogger() = default;
    virtual void log(const LogEvent& event) = 0;
    virtual void writeFormatted(const std::string& formattedLine) = 0;
    virtual void setFormatter(std::unique_ptr<ILogFormatter> formatter) = 0;
    virtual std::string loggerName() const = 0;
};

template <typename T>
std::string streamToString(const T& obj) {
    std::ostringstream oss;
    oss << obj;
    return oss.str();
}
