#pragma once
#include "LoggingProxy.hpp"
#include "ProductFactory.hpp"
#include "ShopMediator.hpp"
#include "ShopServices.hpp"
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

class ICommand;
class CommandParser;

class ShopFacade {
private:
    std::shared_ptr<LoggingProxy> loggingProxy_;
    std::shared_ptr<ILogger> logger_;

    std::unordered_map<std::string, Warehouse> warehouses_;
    std::unordered_map<std::string, std::unique_ptr<ProductFactory>> factories_;
    OrderManager orderManager_;
    PriceManager priceManager_;
    ErrorHandler errorHandler_;

    std::shared_ptr<CourierDelivery> courierRaw_;
    std::shared_ptr<PickupDelivery> pickupRaw_;
    std::shared_ptr<PostalDelivery> postalRaw_;
    std::shared_ptr<DeliveryProxy> courierProxy_;
    std::shared_ptr<DeliveryProxy> pickupProxy_;
    std::shared_ptr<DeliveryProxy> postalProxy_;
    std::unique_ptr<OrderMediator> mediator_;
    std::string defaultRegion_ = "SPB";

    Warehouse& getWarehouse(const std::string& name);
    const Warehouse& getWarehouse(const std::string& name) const;

public:
    explicit ShopFacade(size_t mainCapacity = 20,
                        size_t branchCapacity = 10,
                        size_t maxActiveOrdersPerCustomer = 5,
                        DeliveryProxy::LogSink deliveryLogSink = nullptr,
                        std::shared_ptr<LoggingProxy> loggingProxy = nullptr);

    // Единый вход для строковых команд: разбор через цепочку + логирование USER / ERROR
    std::string processInput(const std::string& line, const CommandParser& parser);
    std::string executeCommand(const ICommand& command);

    // Управление логированием (делегирование в LoggingProxy)
    void setLogger(const std::string& type, const std::string& filePath = "");
    void setLogFormat(const std::string& formatType);
    std::shared_ptr<LoggingProxy> getLoggingProxy() const noexcept { return loggingProxy_; }
    std::shared_ptr<ILogger> getLogger() const noexcept { return logger_; }

    // Управление товарами и складами
    int addProduct(const std::string& productType,
                   const std::string& name,
                   const Price& price,
                   const Quantity& quantity,
                   const Weight& weight,
                   const std::string& warehouseName = "main");

    Price changeProductPrice(int productId,
                             const Price& newPrice,
                             const std::string& warehouseName = "main",
                             const std::string& actor = "admin");
    void changeProductQuantity(int productId, int delta, const std::string& warehouseName = "main");
    void transferProduct(int productId, const std::string& fromWarehouse, const std::string& toWarehouse);
    void removeProduct(int productId, const std::string& warehouseName = "main");

    // Управление заказами
    int createOrder(const std::string& customerId,
                    const std::string& region,
                    const std::vector<OrderItemSpec>& items,
                    const std::string& deliveryName,
                    const std::vector<DiscountSpec>& discounts = {});

    void confirmPayment(int orderId);
    void shipOrder(int orderId);
    void deliverOrder(int orderId);
    CancelOrderResult cancelOrder(int orderId);

    // Просмотр состояния, статистики, настроек и статуса
    std::string formatProducts(const std::string& warehouseName = "main", bool emitWarehouseLog = false) const;
    std::string formatOrders() const;
    std::string formatStatistics() const;
    std::string formatSettings() const;
    std::string formatStatus() const;

    // Доступ к подсистемам
    void subscribeOrderObserver(IOrderObserver* observer);
    void unsubscribeOrderObserver(IOrderObserver* observer);
    const OrderManager& getOrderManager() const noexcept { return orderManager_; }
    const OrderMediator& getMediator() const noexcept { return *mediator_; }
    const Warehouse& getMainWarehouse() const { return getWarehouse("main"); }
    const Warehouse& getBranchWarehouse() const { return getWarehouse("branch"); }
    std::shared_ptr<CourierDelivery> getCourierDeliveryRaw() const noexcept { return courierRaw_; }
    std::shared_ptr<PostalDelivery> getPostalDeliveryRaw() const noexcept { return postalRaw_; }
    std::shared_ptr<PickupDelivery> getPickupDeliveryRaw() const noexcept { return pickupRaw_; }
    std::shared_ptr<DeliveryProxy> getDeliveryProxy(const std::string& name) const {
        return mediator_->getDeliveryProxy(name);
    }
    const std::string& getDefaultRegion() const noexcept { return defaultRegion_; }
};
