#include "ShopFacade.hpp"
#include "CommandChain.hpp"
#include "Commands.hpp"
#include <sstream>
#include <stdexcept>

ShopFacade::ShopFacade(size_t mainCapacity,
                       size_t branchCapacity,
                       size_t maxActiveOrdersPerCustomer,
                       DeliveryProxy::LogSink deliveryLogSink,
                       std::shared_ptr<LoggingProxy> loggingProxy)
    : loggingProxy_(loggingProxy ? std::move(loggingProxy)
                                 : std::make_shared<LoggingProxy>(
                                       std::make_unique<NullLogger>(),
                                       std::make_unique<TextFormatter>())),
      logger_(loggingProxy_),
      orderManager_(maxActiveOrdersPerCustomer, logger_),
      priceManager_(logger_),
      errorHandler_(logger_) {
    warehouses_.emplace("main", Warehouse(mainCapacity, "main", logger_));
    warehouses_.emplace("branch", Warehouse(branchCapacity, "branch", logger_));

    factories_.emplace("Smartphone", std::make_unique<SmartphoneFactory>());
    factories_.emplace("Laptop", std::make_unique<LaptopFactory>());
    factories_.emplace("TShirt", std::make_unique<TShirtFactory>());
    factories_.emplace("Jacket", std::make_unique<JacketFactory>());
    factories_.emplace("Milk", std::make_unique<MilkFactory>());
    factories_.emplace("Bread", std::make_unique<BreadFactory>());

    courierRaw_ = std::make_shared<CourierDelivery>();
    pickupRaw_ = std::make_shared<PickupDelivery>();
    postalRaw_ = std::make_shared<PostalDelivery>();

    courierProxy_ = std::make_shared<DeliveryProxy>(courierRaw_, deliveryLogSink);
    pickupProxy_ = std::make_shared<DeliveryProxy>(pickupRaw_, deliveryLogSink);
    postalProxy_ = std::make_shared<DeliveryProxy>(postalRaw_, deliveryLogSink);

    std::unordered_map<std::string, std::shared_ptr<DeliveryProxy>> proxies{
        {"courier", courierProxy_},
        {"pickup", pickupProxy_},
        {"postal", postalProxy_}
    };

    mediator_ = std::make_unique<OrderMediator>(
        getWarehouse("main"), orderManager_, std::move(proxies));
}

Warehouse& ShopFacade::getWarehouse(const std::string& name) {
    auto it = warehouses_.find(name);
    if (it == warehouses_.end()) {
        throw std::invalid_argument("Unknown warehouse: " + name + " (available: main, branch)");
    }
    return it->second;
}

const Warehouse& ShopFacade::getWarehouse(const std::string& name) const {
    auto it = warehouses_.find(name);
    if (it == warehouses_.end()) {
        throw std::invalid_argument("Unknown warehouse: " + name + " (available: main, branch)");
    }
    return it->second;
}

std::string ShopFacade::processInput(const std::string& line, const CommandParser& parser) {
    std::unique_ptr<ICommand> cmd;
    try {
        cmd = parser.parse(line);
    } catch (const UnknownCommandError& ex) {
        errorHandler_.reportError("Unknown command", ex.what());
        throw;
    } catch (const InvalidArgumentsError& ex) {
        errorHandler_.reportError("Invalid arguments", ex.what());
        throw;
    }

    if (!cmd) {
        return "";
    }

    if (cmd->shouldLogUserAction() && logger_) {
        logger_->log(LogEvent(LogLevel::INFO, "USER", line));
    }

    try {
        return executeCommand(*cmd);
    } catch (const std::exception& ex) {
        errorHandler_.reportError(cmd->name(), ex.what());
        throw;
    }
}

std::string ShopFacade::executeCommand(const ICommand& command) {
    return command.execute(*this);
}

void ShopFacade::setLogger(const std::string& type, const std::string& filePath) {
    loggingProxy_->setLoggerFromString(type, filePath);
}

void ShopFacade::setLogFormat(const std::string& formatType) {
    loggingProxy_->setFormatterFromString(formatType);
}

int ShopFacade::addProduct(const std::string& productType,
                           const std::string& name,
                           const Price& price,
                           const Quantity& quantity,
                           const Weight& weight,
                           const std::string& warehouseName) {
    auto fIt = factories_.find(productType);
    if (fIt == factories_.end()) {
        throw std::invalid_argument(
            "Unknown product type: " + productType +
            " (available: Smartphone, Laptop, TShirt, Jacket, Milk, Bread)");
    }
    Warehouse& wh = getWarehouse(warehouseName);
    auto product = fIt->second->createProduct(name, price, quantity, weight);
    const int id = product->getId();
    wh.addProduct(std::move(product));
    return id;
}

Price ShopFacade::changeProductPrice(int productId,
                                     const Price& newPrice,
                                     const std::string& warehouseName,
                                     const std::string& actor) {
    Warehouse& wh = getWarehouse(warehouseName);
    return priceManager_.changePrice(wh, productId, newPrice, actor);
}

void ShopFacade::changeProductQuantity(int productId, int delta, const std::string& warehouseName) {
    Warehouse& wh = getWarehouse(warehouseName);
    Product* product = wh.findById(productId);
    if (!product) {
        throw std::out_of_range("Product ID " + std::to_string(productId) + " not found in warehouse " + warehouseName);
    }

    const long long newPhysical = static_cast<long long>(product->getQuantity().getValue()) + delta;
    if (newPhysical < 0) {
        throw std::invalid_argument("Resulting physical quantity cannot be negative");
    }
    if (warehouseName == "main") {
        const int reserved = mediator_->reservedQuantity(productId);
        if (newPhysical < reserved) {
            throw std::logic_error(
                "Cannot reduce stock below reserved quantity (" + std::to_string(reserved) +
                ") for product ID " + std::to_string(productId));
        }
    }
    wh.changeProductStock(productId, delta, delta >= 0 ? "restock" : "write-off");
}

void ShopFacade::transferProduct(int productId, const std::string& fromWarehouse, const std::string& toWarehouse) {
    Warehouse& src = getWarehouse(fromWarehouse);
    Warehouse& dst = getWarehouse(toWarehouse);
    Product* product = src.findById(productId);
    if (!product) {
        throw std::out_of_range("Product ID " + std::to_string(productId) + " not found in warehouse " + fromWarehouse);
    }
    if (fromWarehouse == "main" && mediator_->hasActiveReservation(productId)) {
        throw std::logic_error(
            "Cannot transfer product ID " + std::to_string(productId) +
            " while it has active order reservations (" +
            std::to_string(mediator_->reservedQuantity(productId)) + ")");
    }
    product->transferTo(dst);
}

void ShopFacade::removeProduct(int productId, const std::string& warehouseName) {
    Warehouse& wh = getWarehouse(warehouseName);
    if (!wh.findById(productId)) {
        throw std::out_of_range("Product ID " + std::to_string(productId) + " not found in warehouse " + warehouseName);
    }
    if (warehouseName == "main" && mediator_->hasActiveReservation(productId)) {
        throw std::logic_error(
            "Cannot remove product ID " + std::to_string(productId) +
            " while it has active order reservations (" +
            std::to_string(mediator_->reservedQuantity(productId)) + ")");
    }
    wh.removeById(productId);
}

int ShopFacade::createOrder(const std::string& customerId,
                            const std::string& region,
                            const std::vector<OrderItemSpec>& items,
                            const std::string& deliveryName,
                            const std::vector<DiscountSpec>& discounts) {
    const std::string targetRegion = region.empty() ? defaultRegion_ : region;
    Order& order = mediator_->createOrder(customerId, targetRegion, items, deliveryName, discounts);
    return order.getId();
}

void ShopFacade::confirmPayment(int orderId) {
    mediator_->confirmPayment(orderId);
}

void ShopFacade::shipOrder(int orderId) {
    mediator_->shipOrder(orderId);
}

void ShopFacade::deliverOrder(int orderId) {
    mediator_->deliverOrder(orderId);
}

CancelOrderResult ShopFacade::cancelOrder(int orderId) {
    return mediator_->cancelOrder(orderId);
}

std::string ShopFacade::formatProducts(const std::string& warehouseName, bool emitWarehouseLog) const {
    const Warehouse& wh = getWarehouse(warehouseName);
    if (emitWarehouseLog && logger_) {
        logger_->log(LogEvent(LogLevel::INFO, "WAREHOUSE", streamToString(wh)));
    }
    std::ostringstream oss;
    oss << "Warehouse [" << warehouseName << "] (" << wh.size() << "/" << wh.maxSize() << "):\n";
    if (wh.empty()) {
        oss << "  (empty)\n";
        return oss.str();
    }
    for (const auto& item : wh) {
        const int physical = item.getQuantity().getValue();
        const int reserved = (warehouseName == "main") ? mediator_->reservedQuantity(item.getId()) : 0;
        const int available = physical - reserved;
        oss << "  " << item
            << " | reserved=" << reserved << ", available=" << available << "\n";
    }
    return oss.str();
}

std::string ShopFacade::formatOrders() const {
    const auto orders = orderManager_.listOrders();
    std::ostringstream oss;
    oss << "Orders (" << orders.size() << "):\n";
    if (orders.empty()) {
        oss << "  (no orders)\n";
        return oss.str();
    }
    for (const Order* o : orders) {
        oss << "  " << *o << "\n";
        for (const auto& item : o->getItems()) {
            oss << "     - " << (item.isGift ? "[GIFT] " : "")
                << "productId=" << item.productId
                << " \"" << item.name << "\""
                << " x" << item.quantity
                << " @ " << item.unitPriceSnapshot
                << " (" << item.lineWeight().getValue() << " kg)\n";
        }
    }
    return oss.str();
}

std::string ShopFacade::formatStatistics() const {
    std::ostringstream oss;
    oss << "Statistics:\n"
        << "  Unique customers: " << orderManager_.uniqueCustomersCount() << "\n"
        << "  Total orders:     " << orderManager_.listOrders().size() << "\n"
        << "  Gross paid total: " << orderManager_.grossPaidTotal() << "\n"
        << "  Refunds total:    " << orderManager_.refundsTotal() << "\n"
        << "  Net turnover:     " << orderManager_.netTurnover() << "\n";
    return oss.str();
}

std::string ShopFacade::formatSettings() const {
    std::ostringstream oss;
    oss << "Shop Settings:\n"
        << "  Default region:       " << defaultRegion_ << "\n"
        << "  Active order limit:   " << orderManager_.maxActivePerCustomer() << " per customer\n"
        << "  Logging:              logger=" << loggingProxy_->loggerName()
        << ", format=" << loggingProxy_->formatterName() << "\n"
        << "  Warehouses:           main (" << getWarehouse("main").size() << "/" << getWarehouse("main").maxSize()
        << "), branch (" << getWarehouse("branch").size() << "/" << getWarehouse("branch").maxSize() << ")\n"
        << "  Deliveries:           ";

    const auto names = mediator_->availableDeliveryNames();
    for (size_t i = 0; i < names.size(); ++i) {
        if (i > 0) oss << ", ";
        oss << mediator_->getDeliveryProxy(names[i])->describeTariff();
    }
    oss << "\n"
        << "  Discounts:            percent:<0..100>, cashback:<0..100>, free_shipping, gift:<name>\n"
        << "  Price units/rounding: integer kopecks (1 RUB = 100 kop), half-up rounding\n";
    return oss.str();
}

std::string ShopFacade::formatStatus() const {
    std::ostringstream oss;
    oss << "Status: logger=" << loggingProxy_->loggerName()
        << ", format=" << loggingProxy_->formatterName()
        << " | " << getWarehouse("main")
        << " | orders=" << orderManager_.listOrders().size()
        << ", netTurnover=" << orderManager_.netTurnover();
    return oss.str();
}

void ShopFacade::subscribeOrderObserver(IOrderObserver* observer) {
    orderManager_.subscribe(observer);
}

void ShopFacade::unsubscribeOrderObserver(IOrderObserver* observer) {
    orderManager_.unsubscribe(observer);
}
