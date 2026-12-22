#include "Commands.hpp"
#include <sstream>

AddProductCommand::AddProductCommand(std::string productType, std::string name, Price price,
                                     Quantity quantity, Weight weight, std::string warehouse)
    : productType_(std::move(productType)), name_(std::move(name)),
      price_(price), quantity_(quantity), weight_(weight),
      warehouse_(std::move(warehouse)) {}

std::string AddProductCommand::execute(ShopFacade& facade) const {
    const int id = facade.addProduct(productType_, name_, price_, quantity_, weight_, warehouse_);
    std::ostringstream oss;
    oss << "Added " << productType_ << " \"" << name_ << "\" with ID " << id
        << " to warehouse [" << warehouse_ << "] (" << price_
        << ", qty=" << quantity_.getValue()
        << ", weight=" << weight_.getValue() << " kg)";
    return oss.str();
}

ChangePriceCommand::ChangePriceCommand(int productId, Price newPrice,
                                       std::string warehouse, std::string actor)
    : productId_(productId), newPrice_(newPrice),
      warehouse_(std::move(warehouse)), actor_(std::move(actor)) {}

std::string ChangePriceCommand::execute(ShopFacade& facade) const {
    const Price oldPrice = facade.changeProductPrice(productId_, newPrice_, warehouse_, actor_);
    std::ostringstream oss;
    oss << "Updated price for product ID " << productId_
        << " in [" << warehouse_ << "]: " << oldPrice << " -> " << newPrice_
        << " (by " << actor_ << ")";
    return oss.str();
}

ChangeQuantityCommand::ChangeQuantityCommand(int productId, int delta, std::string warehouse)
    : productId_(productId), delta_(delta), warehouse_(std::move(warehouse)) {}

std::string ChangeQuantityCommand::execute(ShopFacade& facade) const {
    facade.changeProductQuantity(productId_, delta_, warehouse_);
    return "Changed stock for product ID " + std::to_string(productId_) +
           " in [" + warehouse_ + "] by " + std::to_string(delta_);
}

TransferProductCommand::TransferProductCommand(int productId, std::string fromWarehouse, std::string toWarehouse)
    : productId_(productId), fromWarehouse_(std::move(fromWarehouse)), toWarehouse_(std::move(toWarehouse)) {}

std::string TransferProductCommand::execute(ShopFacade& facade) const {
    facade.transferProduct(productId_, fromWarehouse_, toWarehouse_);
    return "Transferred product ID " + std::to_string(productId_) +
           " from [" + fromWarehouse_ + "] to [" + toWarehouse_ + "]";
}

RemoveProductCommand::RemoveProductCommand(int productId, std::string warehouse)
    : productId_(productId), warehouse_(std::move(warehouse)) {}

std::string RemoveProductCommand::execute(ShopFacade& facade) const {
    facade.removeProduct(productId_, warehouse_);
    return "Removed product ID " + std::to_string(productId_) + " from [" + warehouse_ + "]";
}

ShowProductsCommand::ShowProductsCommand(std::string warehouse, bool logSnapshot)
    : warehouse_(std::move(warehouse)), logSnapshot_(logSnapshot) {}

std::string ShowProductsCommand::execute(ShopFacade& facade) const {
    return facade.formatProducts(warehouse_, logSnapshot_);
}

CreateOrderCommand::CreateOrderCommand(std::string customerId,
                                       std::string region,
                                       std::vector<OrderItemSpec> items,
                                       std::string deliveryName,
                                       std::vector<DiscountSpec> discounts)
    : customerId_(std::move(customerId)),
      region_(std::move(region)),
      items_(std::move(items)),
      deliveryName_(std::move(deliveryName)),
      discounts_(std::move(discounts)) {}

std::string CreateOrderCommand::execute(ShopFacade& facade) const {
    const int orderId = facade.createOrder(customerId_, region_, items_, deliveryName_, discounts_);
    const Order* order = facade.getOrderManager().findById(orderId);
    return "Created " + streamToString(*order);
}

ConfirmPaymentCommand::ConfirmPaymentCommand(int orderId) : orderId_(orderId) {}

std::string ConfirmPaymentCommand::execute(ShopFacade& facade) const {
    facade.confirmPayment(orderId_);
    const Order* order = facade.getOrderManager().findById(orderId_);
    return "Payment confirmed: " + streamToString(*order);
}

ShipOrderCommand::ShipOrderCommand(int orderId) : orderId_(orderId) {}

std::string ShipOrderCommand::execute(ShopFacade& facade) const {
    facade.shipOrder(orderId_);
    const Order* order = facade.getOrderManager().findById(orderId_);
    return "Order shipped: " + streamToString(*order);
}

DeliverOrderCommand::DeliverOrderCommand(int orderId) : orderId_(orderId) {}

std::string DeliverOrderCommand::execute(ShopFacade& facade) const {
    facade.deliverOrder(orderId_);
    const Order* order = facade.getOrderManager().findById(orderId_);
    return "Order delivered: " + streamToString(*order);
}

CancelOrderCommand::CancelOrderCommand(int orderId) : orderId_(orderId) {}

std::string CancelOrderCommand::execute(ShopFacade& facade) const {
    const CancelOrderResult res = facade.cancelOrder(orderId_);
    const Order* order = facade.getOrderManager().findById(orderId_);
    std::ostringstream oss;
    oss << "Order cancelled: " << *order;
    if (res.refundIssued) {
        oss << " | refund=" << res.refundAmount;
    } else if (res.wasAlreadyCancelled) {
        oss << " | already cancelled (no additional refund)";
    } else {
        oss << " | refund=0.00 RUB (unpaid)";
    }
    return oss.str();
}

std::string ShowOrdersCommand::execute(ShopFacade& facade) const {
    return facade.formatOrders();
}

std::string ShowStatisticsCommand::execute(ShopFacade& facade) const {
    return facade.formatStatistics();
}

std::string ShowSettingsCommand::execute(ShopFacade& facade) const {
    return facade.formatSettings();
}

std::string ShowStatusCommand::execute(ShopFacade& facade) const {
    return facade.formatStatus();
}

SetLoggerCommand::SetLoggerCommand(std::string type, std::string filePath)
    : type_(std::move(type)), filePath_(std::move(filePath)) {}

std::string SetLoggerCommand::execute(ShopFacade& facade) const {
    facade.setLogger(type_, filePath_);
    return "Logger switched to " + facade.getLoggingProxy()->loggerName();
}

SetFormatCommand::SetFormatCommand(std::string formatType)
    : formatType_(std::move(formatType)) {}

std::string SetFormatCommand::execute(ShopFacade& facade) const {
    facade.setLogFormat(formatType_);
    return "Log format switched to " + facade.getLoggingProxy()->formatterName();
}

std::string HelpCommand::execute(ShopFacade&) const {
    return
        "Available commands (prices in RUB as R or R.KK, weights in kg, quotes for names with spaces):\n"
        "  Logging commands (Lab 4):\n"
        "    set_logger <console|null>\n"
        "    set_logger file <filepath>\n"
        "    set_format <text|json|csv>\n"
        "    status\n"
        "  Product & Warehouse commands:\n"
        "    add product <Type> \"<Name>\" <price_rub> <qty> <weight_kg> [warehouse=main]\n"
        "        Types: Smartphone, Laptop, TShirt, Jacket, Milk, Bread\n"
        "    set price <productId> <price_rub> [warehouse=main] [actor=admin]\n"
        "    change price <productId> <price_rub> [warehouse=main] [actor=admin]\n"
        "    change quantity <productId> <delta_int> [warehouse=main]\n"
        "    transfer product <productId> <fromWarehouse> <toWarehouse>\n"
        "    remove product <productId> [warehouse=main]\n"
        "    show products [warehouse=main]\n"
        "    show warehouse [warehouse=main]\n"
        "  Order commands:\n"
        "    create order \"<customer>\" <id>:<qty>[,<id>:<qty>...] <courier|pickup|postal> [region=SPB] [discounts]\n"
        "        Discounts (comma-separated): percent:10,cashback:5,free_shipping,gift:Mug\n"
        "    confirm payment <orderId>\n"
        "    ship order <orderId>\n"
        "    deliver order <orderId>\n"
        "    cancel order <orderId>\n"
        "    show orders\n"
        "  Info commands:\n"
        "    show statistics\n"
        "    show settings\n"
        "    help\n"
        "    exit / quit (in interactive mode)\n"
        "Errors distinguish: [Unknown command], [Invalid arguments], and [Execution error].\n";
}
