#pragma once
#include "Logging.hpp"
#include <memory>
#include <string>

class TextFormatter final : public ILogFormatter {
public:
    std::string name() const override { return "text"; }
    std::string format(const LogEvent& event) const override;
};

class JsonFormatter final : public ILogFormatter {
private:
    static std::string escapeJson(const std::string& input);

public:
    std::string name() const override { return "json"; }
    std::string format(const LogEvent& event) const override;
};

class CsvFormatter final : public ILogFormatter {
private:
    static std::string sanitizeCsvField(const std::string& input);

public:
    std::string name() const override { return "csv"; }
    std::string format(const LogEvent& event) const override;
};

std::unique_ptr<ILogFormatter> createFormatter(const std::string& type);
