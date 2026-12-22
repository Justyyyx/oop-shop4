#pragma once
#include "Commands.hpp"
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

class UnknownCommandError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

class InvalidArgumentsError : public std::invalid_argument {
public:
    using std::invalid_argument::invalid_argument;
};

class CommandHandler {
private:
    std::unique_ptr<CommandHandler> next_;

protected:
    virtual std::unique_ptr<ICommand> tryParse(const std::vector<std::string>& tokens) const = 0;

public:
    virtual ~CommandHandler() = default;

    CommandHandler* setNext(std::unique_ptr<CommandHandler> next);
    std::unique_ptr<ICommand> handle(const std::vector<std::string>& tokens) const;
};

class ProductCommandHandler final : public CommandHandler {
protected:
    std::unique_ptr<ICommand> tryParse(const std::vector<std::string>& tokens) const override;
};

class OrderCommandHandler final : public CommandHandler {
protected:
    std::unique_ptr<ICommand> tryParse(const std::vector<std::string>& tokens) const override;
};

class LoggingCommandHandler final : public CommandHandler {
protected:
    std::unique_ptr<ICommand> tryParse(const std::vector<std::string>& tokens) const override;
};

class InfoCommandHandler final : public CommandHandler {
protected:
    std::unique_ptr<ICommand> tryParse(const std::vector<std::string>& tokens) const override;
};

class CommandParser {
private:
    std::unique_ptr<CommandHandler> head_;

public:
    CommandParser();

    static std::vector<std::string> tokenize(const std::string& input);
    std::unique_ptr<ICommand> parse(const std::string& line) const;
};
