#pragma once
#include "LogFormatters.hpp"
#include "Logging.hpp"
#include <fstream>
#include <iostream>
#include <memory>
#include <string>

class NullLogger final : public ILogger {
public:
    void log(const LogEvent&) override {}
    void writeFormatted(const std::string&) override {}
    void setFormatter(std::unique_ptr<ILogFormatter>) override {}
    std::string loggerName() const override { return "null"; }
};

class ConsoleLogger final : public ILogger {
private:
    std::unique_ptr<ILogFormatter> formatter_;
    std::ostream& out_;

public:
    explicit ConsoleLogger(std::unique_ptr<ILogFormatter> formatter = std::make_unique<TextFormatter>(),
                           std::ostream& out = std::cout);

    void log(const LogEvent& event) override;
    void writeFormatted(const std::string& formattedLine) override;
    void setFormatter(std::unique_ptr<ILogFormatter> formatter) override;
    std::string loggerName() const override { return "console"; }
};

// RAII-владелец файлового дескриптора: открывается в конструкторе, закрывается в деструкторе.
// Независимое копирование явно запрещено; передаётся как зависимость.
class FileLogger final : public ILogger {
private:
    std::string filePath_;
    std::ofstream file_;
    std::unique_ptr<ILogFormatter> formatter_;

public:
    explicit FileLogger(const std::string& filePath,
                        std::unique_ptr<ILogFormatter> formatter = std::make_unique<TextFormatter>(),
                        std::ios::openmode mode = std::ios::out | std::ios::app);
    ~FileLogger() override = default;

    FileLogger(const FileLogger&) = delete;
    FileLogger& operator=(const FileLogger&) = delete;
    FileLogger(FileLogger&&) = delete;
    FileLogger& operator=(FileLogger&&) = delete;

    void log(const LogEvent& event) override;
    void writeFormatted(const std::string& formattedLine) override;
    void setFormatter(std::unique_ptr<ILogFormatter> formatter) override;

    bool isOpen() const noexcept { return file_.is_open(); }
    const std::string& filePath() const noexcept { return filePath_; }
    std::string loggerName() const override { return "file(" + filePath_ + ")"; }

    // Явная симуляция/проверка состояния потока для тестирования ошибок записи
    void simulateWriteFailureForTest() { file_.setstate(std::ios::badbit); }
};
