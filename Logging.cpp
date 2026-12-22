#include "Logging.hpp"
#include <chrono>
#include <ctime>
#include <iomanip>
#include <sstream>

std::string toString(LogLevel level) {
    switch (level) {
        case LogLevel::INFO: return "INFO";
        case LogLevel::WARNING: return "WARNING";
        case LogLevel::ERROR: return "ERROR";
        case LogLevel::ALERT: return "ALERT";
    }
    return "INFO";
}

std::string LogEvent::getCurrentTimestamp() {
    const auto now = std::chrono::system_clock::now();
    const std::time_t t = std::chrono::system_clock::to_time_t(now);
    std::tm tmBuf{};
#if defined(_WIN32)
    localtime_s(&tmBuf, &t);
#else
    localtime_r(&t, &tmBuf);
#endif
    std::ostringstream oss;
    oss << std::put_time(&tmBuf, "%Y-%m-%dT%H:%M:%S");
    return oss.str();
}

LogEvent::LogEvent(LogLevel lvl, std::string src, std::string msg, std::string ts)
    : timestamp(ts.empty() ? getCurrentTimestamp() : std::move(ts)),
      level(lvl),
      source(std::move(src)),
      message(std::move(msg)) {}

std::ostream& operator<<(std::ostream& os, const LogEvent& event) {
    os << "[" << event.timestamp << "] [" << toString(event.level) << "] ["
       << event.source << "] " << event.message;
    return os;
}
