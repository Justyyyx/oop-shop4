#pragma once
#include "OrderSystem.hpp"
#include "Warehouse.hpp"
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

struct OrderItemSpec {
    int productId;
    int quantity;
};

struct DiscountSpec {
    std::string type;
    int paramInt = 0;
    std::string paramStr;
};

struct CancelOrderResult {
    bool wasAlreadyCancelled = false;
    bool refundIssued = false;
    Price refundAmount;
};

class OrderMediator {
private:
    Warehouse& mainWarehouse_;
    OrderManager& orderManager_;
    std::unordered_map<std::string, std::shared_ptr<DeliveryProxy>> deliveries_;

    std::unordered_map<int, int> reservedByProduct_;
    std::unordered_map<int, std::unordered_map<int, int>> reservationsByOrder_;

    std::shared_ptr<DiscountStrategy> buildDiscount(const DiscountSpec& spec) const;

public:
    OrderMediator(Warehouse& mainWarehouse,
                  OrderManager& orderManager,
                  std::unordered_map<std::string, std::shared_ptr<DeliveryProxy>> deliveries);

    int reservedQuantity(int productId) const noexcept;
    int availableQuantity(int productId) const;
    bool hasActiveReservation(int productId) const noexcept;

    std::shared_ptr<DeliveryProxy> getDeliveryProxy(const std::string& deliveryName) const;
    std::vector<std::string> availableDeliveryNames() const;

    Order& createOrder(const std::string& customerId,
                       const std::string& region,
                       const std::vector<OrderItemSpec>& items,
                       const std::string& deliveryName,
                       const std::vector<DiscountSpec>& discounts = {});

    void confirmPayment(int orderId);
    void shipOrder(int orderId);
    void deliverOrder(int orderId);
    CancelOrderResult cancelOrder(int orderId);
};
