#include "CommandChain.hpp"
#include <cctype>
#include <sstream>

namespace {

int parseStrictInt(const std::string& token, const std::string& fieldName) {
    if (token.empty()) {
        throw InvalidArgumentsError("Empty integer value for " + fieldName);
    }
    size_t pos = 0;
    long long val = 0;
    try {
        val = std::stoll(token, &pos);
    } catch (const std::exception&) {
        throw InvalidArgumentsError("Invalid integer for " + fieldName + ": " + token);
    }
    if (pos != token.size()) {
        throw InvalidArgumentsError("Trailing characters in integer for " + fieldName + ": " + token);
    }
    return static_cast<int>(val);
}

double parseStrictDouble(const std::string& token, const std::string& fieldName) {
    if (token.empty()) {
        throw InvalidArgumentsError("Empty number value for " + fieldName);
    }
    size_t pos = 0;
    double val = 0.0;
    try {
        val = std::stod(token, &pos);
    } catch (const std::exception&) {
        throw InvalidArgumentsError("Invalid number for " + fieldName + ": " + token);
    }
    if (pos != token.size()) {
        throw InvalidArgumentsError("Trailing characters in number for " + fieldName + ": " + token);
    }
    return val;
}

Price parsePriceArg(const std::string& token) {
    try {
        return Price::parseRubles(token);
    } catch (const std::exception& ex) {
        throw InvalidArgumentsError(std::string("Invalid price '") + token + "': " + ex.what());
    }
}

std::vector<std::string> splitComma(const std::string& s) {
    std::vector<std::string> parts;
    std::stringstream ss(s);
    std::string item;
    while (std::getline(ss, item, ',')) {
        parts.push_back(item);
    }
    return parts;
}

std::vector<OrderItemSpec> parseOrderItems(const std::string& token) {
    if (token.empty()) {
        throw InvalidArgumentsError("Order items specification cannot be empty");
    }
    std::vector<OrderItemSpec> result;
    for (const auto& entry : splitComma(token)) {
        const size_t colon = entry.find(':');
        if (colon == std::string::npos || entry.find(':', colon + 1) != std::string::npos) {
            throw InvalidArgumentsError("Item must be in format <productId>:<qty>, got: " + entry);
        }
        const int prodId = parseStrictInt(entry.substr(0, colon), "productId");
        const int qty = parseStrictInt(entry.substr(colon + 1), "quantity");
        if (prodId <= 0 || qty <= 0) {
            throw InvalidArgumentsError("productId and quantity must be positive integers");
        }
        result.push_back(OrderItemSpec{prodId, qty});
    }
    if (result.empty()) {
        throw InvalidArgumentsError("Order must contain at least one <productId>:<qty>");
    }
    return result;
}

std::vector<DiscountSpec> parseDiscounts(const std::string& token) {
    std::vector<DiscountSpec> result;
    if (token.empty() || token == "none") {
        return result;
    }
    for (const auto& entry : splitComma(token)) {
        if (entry == "free_shipping") {
            result.push_back(DiscountSpec{"free_shipping", 0, ""});
            continue;
        }
        const size_t colon = entry.find(':');
        if (colon == std::string::npos) {
            throw InvalidArgumentsError("Invalid discount token: " + entry);
        }
        const std::string key = entry.substr(0, colon);
        const std::string val = entry.substr(colon + 1);
        if (key == "percent" || key == "cashback") {
            const int pct = parseStrictInt(val, key + " value");
            if (pct < 0 || pct > 100) {
                throw InvalidArgumentsError(key + " must be in [0, 100]");
            }
            result.push_back(DiscountSpec{key, pct, ""});
        } else if (key == "gift") {
            if (val.empty()) {
                throw InvalidArgumentsError("Gift name cannot be empty");
            }
            result.push_back(DiscountSpec{"gift", 0, val});
        } else {
            throw InvalidArgumentsError("Unknown discount type: " + key);
        }
    }
    return result;
}

} // namespace

CommandHandler* CommandHandler::setNext(std::unique_ptr<CommandHandler> next) {
    next_ = std::move(next);
    return next_.get();
}

std::unique_ptr<ICommand> CommandHandler::handle(const std::vector<std::string>& tokens) const {
    if (auto cmd = tryParse(tokens)) {
        return cmd;
    }
    if (next_) {
        return next_->handle(tokens);
    }
    throw UnknownCommandError("Unknown command: " + tokens.front() +
                              (tokens.size() > 1 ? (" " + tokens[1]) : "") +
                              " (type 'help' for usage)");
}

std::unique_ptr<ICommand> ProductCommandHandler::tryParse(const std::vector<std::string>& tokens) const {
    if (tokens.size() >= 2 && tokens[0] == "add" && tokens[1] == "product") {
        if (tokens.size() != 7 && tokens.size() != 8) {
            throw InvalidArgumentsError(
                "Usage: add product <Type> \"<Name>\" <price_rub> <qty> <weight_kg> [warehouse]");
        }
        const Price price = parsePriceArg(tokens[4]);
        const int qtyVal = parseStrictInt(tokens[5], "quantity");
        const double weightVal = parseStrictDouble(tokens[6], "weight_kg");
        if (qtyVal < 0) {
            throw InvalidArgumentsError("Quantity cannot be negative");
        }
        if (weightVal < 0.0) {
            throw InvalidArgumentsError("Weight cannot be negative");
        }
        const std::string wh = (tokens.size() == 8) ? tokens[7] : "main";
        return std::make_unique<AddProductCommand>(
            tokens[2], tokens[3], price, Quantity(qtyVal), Weight(weightVal), wh);
    }

    if (tokens.size() >= 2 && (tokens[0] == "set" || tokens[0] == "change") && tokens[1] == "price") {
        // set/change price <productId> <price_rub> [warehouse] [actor]
        if (tokens.size() < 4 || tokens.size() > 6) {
            throw InvalidArgumentsError("Usage: change price <productId> <price_rub> [warehouse] [actor]");
        }
        const int id = parseStrictInt(tokens[2], "productId");
        const Price price = parsePriceArg(tokens[3]);
        const std::string wh = (tokens.size() >= 5) ? tokens[4] : "main";
        const std::string actor = (tokens.size() == 6) ? tokens[5] : "admin";
        return std::make_unique<ChangePriceCommand>(id, price, wh, actor);
    }

    if (tokens.size() >= 2 && tokens[0] == "change" && tokens[1] == "quantity") {
        if (tokens.size() != 4 && tokens.size() != 5) {
            throw InvalidArgumentsError("Usage: change quantity <productId> <delta> [warehouse]");
        }
        const int id = parseStrictInt(tokens[2], "productId");
        const int delta = parseStrictInt(tokens[3], "delta");
        const std::string wh = (tokens.size() == 5) ? tokens[4] : "main";
        return std::make_unique<ChangeQuantityCommand>(id, delta, wh);
    }

    if (tokens.size() >= 2 && tokens[0] == "transfer" && tokens[1] == "product") {
        if (tokens.size() != 5) {
            throw InvalidArgumentsError("Usage: transfer product <productId> <fromWarehouse> <toWarehouse>");
        }
        const int id = parseStrictInt(tokens[2], "productId");
        return std::make_unique<TransferProductCommand>(id, tokens[3], tokens[4]);
    }

    if (tokens.size() >= 2 && tokens[0] == "remove" && tokens[1] == "product") {
        if (tokens.size() != 3 && tokens.size() != 4) {
            throw InvalidArgumentsError("Usage: remove product <productId> [warehouse]");
        }
        const int id = parseStrictInt(tokens[2], "productId");
        const std::string wh = (tokens.size() == 4) ? tokens[3] : "main";
        return std::make_unique<RemoveProductCommand>(id, wh);
    }

    if (tokens.size() >= 2 && tokens[0] == "show" &&
        (tokens[1] == "products" || tokens[1] == "warehouse")) {
        if (tokens.size() != 2 && tokens.size() != 3) {
            throw InvalidArgumentsError("Usage: show warehouse [warehouse]");
        }
        const std::string wh = (tokens.size() == 3) ? tokens[2] : "main";
        const bool logSnapshot = (tokens[1] == "warehouse");
        return std::make_unique<ShowProductsCommand>(wh, logSnapshot);
    }

    return nullptr;
}

std::unique_ptr<ICommand> OrderCommandHandler::tryParse(const std::vector<std::string>& tokens) const {
    if (tokens.size() >= 2 && tokens[0] == "create" && tokens[1] == "order") {
        if (tokens.size() < 5 || tokens.size() > 7) {
            throw InvalidArgumentsError(
                "Usage: create order \"<customer>\" <id>:<qty>[,...] <delivery> [region] [discounts]");
        }
        const std::string customer = tokens[2];
        const auto items = parseOrderItems(tokens[3]);
        const std::string delivery = tokens[4];
        const std::string region = (tokens.size() >= 6) ? tokens[5] : "SPB";
        const auto discounts = (tokens.size() == 7) ? parseDiscounts(tokens[6]) : std::vector<DiscountSpec>{};
        return std::make_unique<CreateOrderCommand>(customer, region, items, delivery, discounts);
    }

    if (tokens.size() >= 2 && tokens[0] == "confirm" && tokens[1] == "payment") {
        if (tokens.size() != 3) {
            throw InvalidArgumentsError("Usage: confirm payment <orderId>");
        }
        return std::make_unique<ConfirmPaymentCommand>(parseStrictInt(tokens[2], "orderId"));
    }

    if (tokens.size() >= 2 && tokens[0] == "ship" && tokens[1] == "order") {
        if (tokens.size() != 3) {
            throw InvalidArgumentsError("Usage: ship order <orderId>");
        }
        return std::make_unique<ShipOrderCommand>(parseStrictInt(tokens[2], "orderId"));
    }

    if (tokens.size() >= 2 && tokens[0] == "deliver" && tokens[1] == "order") {
        if (tokens.size() != 3) {
            throw InvalidArgumentsError("Usage: deliver order <orderId>");
        }
        return std::make_unique<DeliverOrderCommand>(parseStrictInt(tokens[2], "orderId"));
    }

    if (tokens.size() >= 2 && tokens[0] == "cancel" && tokens[1] == "order") {
        if (tokens.size() != 3) {
            throw InvalidArgumentsError("Usage: cancel order <orderId>");
        }
        return std::make_unique<CancelOrderCommand>(parseStrictInt(tokens[2], "orderId"));
    }

    if (tokens.size() >= 2 && tokens[0] == "show" && tokens[1] == "orders") {
        if (tokens.size() != 2) {
            throw InvalidArgumentsError("Usage: show orders");
        }
        return std::make_unique<ShowOrdersCommand>();
    }

    return nullptr;
}

std::unique_ptr<ICommand> LoggingCommandHandler::tryParse(const std::vector<std::string>& tokens) const {
    if (tokens.size() >= 1 && tokens[0] == "set_logger") {
        if (tokens.size() == 2 && (tokens[1] == "console" || tokens[1] == "null")) {
            return std::make_unique<SetLoggerCommand>(tokens[1]);
        }
        if (tokens.size() == 3 && tokens[1] == "file") {
            return std::make_unique<SetLoggerCommand>("file", tokens[2]);
        }
        throw InvalidArgumentsError("Usage: set_logger <console|null> OR set_logger file <filepath>");
    }

    if (tokens.size() >= 1 && tokens[0] == "set_format") {
        if (tokens.size() != 2) {
            throw InvalidArgumentsError("Usage: set_format <text|json|csv>");
        }
        if (tokens[1] != "text" && tokens[1] != "json" && tokens[1] != "csv") {
            throw InvalidArgumentsError("Unknown log format: " + tokens[1] + " (expected text, json, csv)");
        }
        return std::make_unique<SetFormatCommand>(tokens[1]);
    }

    return nullptr;
}

std::unique_ptr<ICommand> InfoCommandHandler::tryParse(const std::vector<std::string>& tokens) const {
    if (tokens.size() >= 2 && tokens[0] == "show" && tokens[1] == "statistics") {
        if (tokens.size() != 2) {
            throw InvalidArgumentsError("Usage: show statistics");
        }
        return std::make_unique<ShowStatisticsCommand>();
    }

    if (tokens.size() >= 2 && tokens[0] == "show" && tokens[1] == "settings") {
        if (tokens.size() != 2) {
            throw InvalidArgumentsError("Usage: show settings");
        }
        return std::make_unique<ShowSettingsCommand>();
    }

    if (tokens.size() >= 1 && tokens[0] == "status") {
        if (tokens.size() != 1) {
            throw InvalidArgumentsError("Usage: status");
        }
        return std::make_unique<ShowStatusCommand>();
    }

    if (tokens.size() >= 1 && tokens[0] == "help") {
        if (tokens.size() != 1) {
            throw InvalidArgumentsError("Usage: help");
        }
        return std::make_unique<HelpCommand>();
    }

    return nullptr;
}

CommandParser::CommandParser() {
    auto productH = std::make_unique<ProductCommandHandler>();
    auto orderH = std::make_unique<OrderCommandHandler>();
    auto logH = std::make_unique<LoggingCommandHandler>();
    auto infoH = std::make_unique<InfoCommandHandler>();

    productH->setNext(std::move(orderH))
            ->setNext(std::move(logH))
            ->setNext(std::move(infoH));
    head_ = std::move(productH);
}

std::vector<std::string> CommandParser::tokenize(const std::string& input) {
    std::vector<std::string> tokens;
    std::string current;
    bool inQuotes = false;
    bool tokenStarted = false;

    for (size_t i = 0; i < input.size(); ++i) {
        const char ch = input[i];
        if (ch == '"') {
            inQuotes = !inQuotes;
            tokenStarted = true;
            continue;
        }
        if (!inQuotes && std::isspace(static_cast<unsigned char>(ch))) {
            if (tokenStarted) {
                tokens.push_back(current);
                current.clear();
                tokenStarted = false;
            }
            continue;
        }
        current.push_back(ch);
        tokenStarted = true;
    }

    if (inQuotes) {
        throw InvalidArgumentsError("Unclosed double quote in input");
    }
    if (tokenStarted) {
        tokens.push_back(current);
    }
    return tokens;
}

std::unique_ptr<ICommand> CommandParser::parse(const std::string& line) const {
    const auto tokens = tokenize(line);
    if (tokens.empty()) {
        return nullptr;
    }
    return head_->handle(tokens);
}
