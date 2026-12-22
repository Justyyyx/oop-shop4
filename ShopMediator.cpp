#include "ShopMediator.hpp"
#include <algorithm>
#include <stdexcept>

OrderMediator::OrderMediator(Warehouse& mainWarehouse,
                             OrderManager& orderManager,
                             std::unordered_map<std::string, std::shared_ptr<DeliveryProxy>> deliveries)
    : mainWarehouse_(mainWarehouse),
      orderManager_(orderManager),
      deliveries_(std::move(deliveries)) {}

int OrderMediator::reservedQuantity(int productId) const noexcept {
    auto it = reservedByProduct_.find(productId);
    return it == reservedByProduct_.end() ? 0 : it->second;
}

int OrderMediator::availableQuantity(int productId) const {
    const Product* product = mainWarehouse_.findById(productId);
    if (!product) {
        throw std::out_of_range("Product with ID " + std::to_string(productId) + " not found in main warehouse");
    }
    const int physical = product->getQuantity().getValue();
    const int reserved = reservedQuantity(productId);
    return std::max(0, physical - reserved);
}

bool OrderMediator::hasActiveReservation(int productId) const noexcept {
    return reservedQuantity(productId) > 0;
}

std::shared_ptr<DeliveryProxy> OrderMediator::getDeliveryProxy(const std::string& deliveryName) const {
    auto it = deliveries_.find(deliveryName);
    if (it == deliveries_.end()) {
        throw std::invalid_argument("Unknown delivery method: " + deliveryName);
    }
    return it->second;
}

std::vector<std::string> OrderMediator::availableDeliveryNames() const {
    std::vector<std::string> names;
    names.reserve(deliveries_.size());
    for (const auto& kv : deliveries_) {
        names.push_back(kv.first);
    }
    std::sort(names.begin(), names.end());
    return names;
}

std::shared_ptr<DiscountStrategy> OrderMediator::buildDiscount(const DiscountSpec& spec) const {
    if (spec.type == "percent") {
        return std::make_shared<PercentageDiscount>(spec.paramInt);
    }
    if (spec.type == "cashback") {
        return std::make_shared<CashbackDiscount>(spec.paramInt);
    }
    if (spec.type == "free_shipping") {
        return std::make_shared<FreeShippingDiscount>();
    }
    if (spec.type == "gift") {
        return std::make_shared<GiftDiscount>(spec.paramStr.empty() ? "Bonus Gift" : spec.paramStr);
    }
    throw std::invalid_argument("Unknown discount type: " + spec.type);
}

Order& OrderMediator::createOrder(const std::string& customerId,
                                  const std::string& region,
                                  const std::vector<OrderItemSpec>& items,
                                  const std::string& deliveryName,
                                  const std::vector<DiscountSpec>& discounts) {
    if (items.empty()) {
        throw std::invalid_argument("Order must contain at least one item");
    }

    auto deliveryProxy = getDeliveryProxy(deliveryName);

    std::vector<std::shared_ptr<DiscountStrategy>> strategies;
    strategies.reserve(discounts.size());
    for (const auto& d : discounts) {
        strategies.push_back(buildDiscount(d));
    }

    std::unordered_map<int, int> requestedTotals;
    for (const auto& spec : items) {
        if (spec.quantity <= 0) {
            throw std::invalid_argument("Order item quantity must be positive");
        }
        requestedTotals[spec.productId] += spec.quantity;
    }

    for (const auto& kv : requestedTotals) {
        const int prodId = kv.first;
        const int totalNeeded = kv.second;
        const int avail = availableQuantity(prodId);
        if (totalNeeded > avail) {
            throw std::runtime_error(
                "Insufficient available stock for product ID " + std::to_string(prodId) +
                ": requested " + std::to_string(totalNeeded) +
                ", available " + std::to_string(avail));
        }
    }

    auto draft = orderManager_.createDraftOrder(customerId, region);
    for (const auto& spec : items) {
        const Product* p = mainWarehouse_.findById(spec.productId);
        draft->addItem(*p, spec.quantity);
    }
    for (const auto& strat : strategies) {
        draft->applyDiscount(strat);
    }

    draft->setDelivery(deliveryProxy, region);

    Order& committed = orderManager_.commitOrder(std::move(draft));
    const int orderId = committed.getId();
    for (const auto& kv : requestedTotals) {
        reservedByProduct_[kv.first] += kv.second;
    }
    reservationsByOrder_[orderId] = std::move(requestedTotals);
    return committed;
}

void OrderMediator::confirmPayment(int orderId) {
    Order* order = orderManager_.findById(orderId);
    if (!order) {
        throw std::out_of_range("Order #" + std::to_string(orderId) + " not found");
    }
    order->pay();
}

void OrderMediator::shipOrder(int orderId) {
    Order* order = orderManager_.findById(orderId);
    if (!order) {
        throw std::out_of_range("Order #" + std::to_string(orderId) + " not found");
    }
    if (order->getStatus() == OrderStatus::Shipped || order->getStatus() == OrderStatus::Delivered) {
        return;
    }
    if (order->getStatus() != OrderStatus::Paid) {
        throw std::logic_error("Order #" + std::to_string(orderId) + " cannot be shipped: payment not confirmed");
    }

    auto delivery = order->getDelivery();
    if (!delivery) {
        throw std::logic_error("Order #" + std::to_string(orderId) + " has no delivery selected");
    }
    (void)delivery->getCost(*order);

    // Защитная проверка перед изменением статуса: физического остатка достаточно по всем строкам резерва
    auto resIt = reservationsByOrder_.find(orderId);
    if (resIt != reservationsByOrder_.end()) {
        for (const auto& kv : resIt->second) {
            const Product* p = mainWarehouse_.findById(kv.first);
            if (!p) {
                throw std::logic_error("Stock desync on ship: product ID " +
                                       std::to_string(kv.first) + " missing from main warehouse");
            }
            if (p->getQuantity().getValue() < kv.second) {
                throw std::logic_error("Stock desync on ship for product ID " +
                                       std::to_string(kv.first) + ": physical=" +
                                       std::to_string(p->getQuantity().getValue()) +
                                       " < reserved=" + std::to_string(kv.second));
            }
        }
    }

    order->ship();

    if (resIt != reservationsByOrder_.end()) {
        for (const auto& kv : resIt->second) {
            mainWarehouse_.changeProductStock(kv.first, -kv.second,
                                              "shipped order #" + std::to_string(orderId));
            auto rIt = reservedByProduct_.find(kv.first);
            if (rIt != reservedByProduct_.end()) {
                rIt->second = std::max(0, rIt->second - kv.second);
                if (rIt->second == 0) {
                    reservedByProduct_.erase(rIt);
                }
            }
        }
        reservationsByOrder_.erase(resIt);
    }
}

void OrderMediator::deliverOrder(int orderId) {
    Order* order = orderManager_.findById(orderId);
    if (!order) {
        throw std::out_of_range("Order #" + std::to_string(orderId) + " not found");
    }
    order->deliver();
}

CancelOrderResult OrderMediator::cancelOrder(int orderId) {
    Order* order = orderManager_.findById(orderId);
    if (!order) {
        throw std::out_of_range("Order #" + std::to_string(orderId) + " not found");
    }
    CancelOrderResult result;
    if (order->getStatus() == OrderStatus::Cancelled) {
        result.wasAlreadyCancelled = true;
        return result;
    }

    const bool wasPaid = (order->getStatus() == OrderStatus::Paid);
    const Price expectedRefund = wasPaid ? order->getPaidTotalSnapshot() : Price::fromKopecks(0);
    const Price refundsBefore = orderManager_.refundsTotal();

    order->cancel();

    if (wasPaid) {
        const Price actualDelta = orderManager_.refundsTotal() - refundsBefore;
        if (actualDelta != expectedRefund) {
            throw std::logic_error("Recorded refund does not match order paidSnapshot");
        }
        result.refundIssued = true;
        result.refundAmount = actualDelta;
    }

    auto resIt = reservationsByOrder_.find(orderId);
    if (resIt != reservationsByOrder_.end()) {
        for (const auto& kv : resIt->second) {
            auto rIt = reservedByProduct_.find(kv.first);
            if (rIt != reservedByProduct_.end()) {
                rIt->second = std::max(0, rIt->second - kv.second);
                if (rIt->second == 0) {
                    reservedByProduct_.erase(rIt);
                }
            }
        }
        reservationsByOrder_.erase(resIt);
    }
    return result;
}
