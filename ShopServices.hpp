#pragma once
#include "Attributes.hpp"
#include "Logging.hpp"
#include "Warehouse.hpp"
#include <memory>
#include <string>

class PriceManager {
private:
    std::shared_ptr<ILogger> logger_;

public:
    explicit PriceManager(std::shared_ptr<ILogger> logger = nullptr);

    void setLogger(std::shared_ptr<ILogger> logger);
    Price changePrice(Warehouse& warehouse,
                      int productId,
                      const Price& newPrice,
                      const std::string& actor = "admin") const;
};

class ErrorHandler {
private:
    std::shared_ptr<ILogger> logger_;

public:
    explicit ErrorHandler(std::shared_ptr<ILogger> logger = nullptr);

    void setLogger(std::shared_ptr<ILogger> logger);
    void reportError(const std::string& context, const std::string& message) const;
};
