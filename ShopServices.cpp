#include "ShopServices.hpp"
#include <sstream>
#include <stdexcept>

PriceManager::PriceManager(std::shared_ptr<ILogger> logger)
    : logger_(std::move(logger)) {}

void PriceManager::setLogger(std::shared_ptr<ILogger> logger) {
    logger_ = std::move(logger);
}

Price PriceManager::changePrice(Warehouse& warehouse,
                                int productId,
                                const Price& newPrice,
                                const std::string& actor) const {
    Product* product = warehouse.findById(productId);
    if (!product) {
        throw std::out_of_range("Product ID " + std::to_string(productId) +
                                " not found in warehouse " + warehouse.getName());
    }
    const Price oldPrice = product->getPrice();
    product->setPrice(newPrice);

    if (logger_) {
        std::ostringstream oss;
        oss << "price change (" << warehouse.getName() << ", user=" << actor << "): "
            << oldPrice << " -> " << newPrice << " | " << *product;
        logger_->log(LogEvent(LogLevel::INFO, "PRICE", oss.str()));
    }
    return oldPrice;
}

ErrorHandler::ErrorHandler(std::shared_ptr<ILogger> logger)
    : logger_(std::move(logger)) {}

void ErrorHandler::setLogger(std::shared_ptr<ILogger> logger) {
    logger_ = std::move(logger);
}

void ErrorHandler::reportError(const std::string& context, const std::string& message) const {
    if (logger_) {
        std::ostringstream oss;
        oss << context << ": " << message;
        logger_->log(LogEvent(LogLevel::ERROR, "ERROR", oss.str()));
    }
}
