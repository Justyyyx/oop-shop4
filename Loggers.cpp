#include "Loggers.hpp"
#include <stdexcept>

ConsoleLogger::ConsoleLogger(std::unique_ptr<ILogFormatter> formatter, std::ostream& out)
    : formatter_(formatter ? std::move(formatter) : std::make_unique<TextFormatter>()),
      out_(out) {}

void ConsoleLogger::log(const LogEvent& event) {
    writeFormatted(formatter_->format(event));
}

void ConsoleLogger::writeFormatted(const std::string& formattedLine) {
    out_ << formattedLine << "\n";
    out_.flush();
    if (!out_.good()) {
        throw std::runtime_error("ConsoleLogger: output stream write failed");
    }
}

void ConsoleLogger::setFormatter(std::unique_ptr<ILogFormatter> formatter) {
    if (!formatter) {
        throw std::invalid_argument("ConsoleLogger: formatter cannot be null");
    }
    formatter_ = std::move(formatter);
}

FileLogger::FileLogger(const std::string& filePath,
                       std::unique_ptr<ILogFormatter> formatter,
                       std::ios::openmode mode)
    : filePath_(filePath),
      file_(filePath, mode),
      formatter_(formatter ? std::move(formatter) : std::make_unique<TextFormatter>()) {
    if (filePath_.empty()) {
        throw std::invalid_argument("FileLogger: file path cannot be empty");
    }
    if (!file_.is_open() || !file_.good()) {
        throw std::runtime_error("FileLogger: failed to open log file '" + filePath_ + "'");
    }
}

void FileLogger::log(const LogEvent& event) {
    writeFormatted(formatter_->format(event));
}

void FileLogger::writeFormatted(const std::string& formattedLine) {
    if (!file_.is_open()) {
        throw std::runtime_error("FileLogger: log file is not open: " + filePath_);
    }
    file_ << formattedLine << "\n";
    file_.flush();
    if (!file_.good()) {
        throw std::runtime_error("FileLogger: write error on file '" + filePath_ + "'");
    }
}

void FileLogger::setFormatter(std::unique_ptr<ILogFormatter> formatter) {
    if (!formatter) {
        throw std::invalid_argument("FileLogger: formatter cannot be null");
    }
    formatter_ = std::move(formatter);
}
