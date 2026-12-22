#pragma once
#include "LogFormatters.hpp"
#include "Loggers.hpp"
#include "Logging.hpp"
#include <memory>
#include <string>

// Паттерн «Прокси»: реализует ILogger, владеет текущим логгером и форматтером,
// позволяет динамически переключать получателя (console/file/null) и формат (text/json/csv)
// без изменения клиентского кода подсистем.
class LoggingProxy final : public ILogger {
private:
    std::unique_ptr<ILogger> currentLogger_;
    std::unique_ptr<ILogFormatter> formatter_;

public:
    LoggingProxy(std::unique_ptr<ILogger> initialLogger = std::make_unique<ConsoleLogger>(),
                 std::unique_ptr<ILogFormatter> initialFormatter = std::make_unique<TextFormatter>());

    void log(const LogEvent& event) override;
    void writeFormatted(const std::string& formattedLine) override;

    void setLogger(std::unique_ptr<ILogger> newLogger);
    void setFormatter(std::unique_ptr<ILogFormatter> newFormatter) override;

    void setLoggerFromString(const std::string& type, const std::string& filePath = "");
    void setFormatterFromString(const std::string& type);

    std::string loggerName() const override;
    std::string formatterName() const;
};
