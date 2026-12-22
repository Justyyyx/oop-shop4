#include "LoggingProxy.hpp"
#include <stdexcept>

LoggingProxy::LoggingProxy(std::unique_ptr<ILogger> initialLogger,
                           std::unique_ptr<ILogFormatter> initialFormatter)
    : currentLogger_(initialLogger ? std::move(initialLogger) : std::make_unique<NullLogger>()),
      formatter_(initialFormatter ? std::move(initialFormatter) : std::make_unique<TextFormatter>()) {}

void LoggingProxy::log(const LogEvent& event) {
    if (!currentLogger_ || !formatter_) {
        return;
    }
    const std::string formatted = formatter_->format(event);
    currentLogger_->writeFormatted(formatted);
}

void LoggingProxy::writeFormatted(const std::string& formattedLine) {
    if (!currentLogger_) {
        return;
    }
    currentLogger_->writeFormatted(formattedLine);
}

void LoggingProxy::setLogger(std::unique_ptr<ILogger> newLogger) {
    if (!newLogger) {
        throw std::invalid_argument("LoggingProxy: logger cannot be null");
    }
    // Замена unique_ptr гарантированно закрывает предыдущий FileLogger через деструктор (RAII)
    currentLogger_ = std::move(newLogger);
}

void LoggingProxy::setFormatter(std::unique_ptr<ILogFormatter> newFormatter) {
    if (!newFormatter) {
        throw std::invalid_argument("LoggingProxy: formatter cannot be null");
    }
    formatter_ = std::move(newFormatter);
}

void LoggingProxy::setLoggerFromString(const std::string& type, const std::string& filePath) {
    if (type == "console") {
        setLogger(std::make_unique<ConsoleLogger>());
        return;
    }
    if (type == "null") {
        setLogger(std::make_unique<NullLogger>());
        return;
    }
    if (type == "file") {
        if (filePath.empty()) {
            throw std::invalid_argument("File logger requires a file path: set_logger file <path>");
        }
        // Сначала конструируем новый FileLogger (если путь битый, старый логгер не потеряется)
        auto next = std::make_unique<FileLogger>(filePath);
        setLogger(std::move(next));
        return;
    }
    throw std::invalid_argument("Unknown logger type: " + type + " (supported: console, file, null)");
}

void LoggingProxy::setFormatterFromString(const std::string& type) {
    setFormatter(createFormatter(type));
}

std::string LoggingProxy::loggerName() const {
    return currentLogger_ ? currentLogger_->loggerName() : "none";
}

std::string LoggingProxy::formatterName() const {
    return formatter_ ? formatter_->name() : "none";
}
