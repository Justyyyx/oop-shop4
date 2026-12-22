#pragma once
#include "ShopFacade.hpp"
#include <string>
#include <vector>

class ICommand {
public:
    virtual ~ICommand() = default;
    virtual std::string name() const = 0;
    virtual bool shouldLogUserAction() const noexcept { return true; }
    virtual std::string execute(ShopFacade& facade) const = 0;
};

class AddProductCommand final : public ICommand {
    std::string productType_;
    std::string name_;
    Price price_;
    Quantity quantity_;
    Weight weight_;
    std::string warehouse_;
public:
    AddProductCommand(std::string productType, std::string name, Price price,
                      Quantity quantity, Weight weight, std::string warehouse = "main");
    std::string name() const override { return "add product"; }
    std::string execute(ShopFacade& facade) const override;
};

class ChangePriceCommand final : public ICommand {
    int productId_;
    Price newPrice_;
    std::string warehouse_;
    std::string actor_;
public:
    ChangePriceCommand(int productId, Price newPrice,
                       std::string warehouse = "main", std::string actor = "admin");
    std::string name() const override { return "change price"; }
    std::string execute(ShopFacade& facade) const override;
};

class ChangeQuantityCommand final : public ICommand {
    int productId_;
    int delta_;
    std::string warehouse_;
public:
    ChangeQuantityCommand(int productId, int delta, std::string warehouse = "main");
    std::string name() const override { return "change quantity"; }
    std::string execute(ShopFacade& facade) const override;
};

class TransferProductCommand final : public ICommand {
    int productId_;
    std::string fromWarehouse_;
    std::string toWarehouse_;
public:
    TransferProductCommand(int productId, std::string fromWarehouse, std::string toWarehouse);
    std::string name() const override { return "transfer product"; }
    std::string execute(ShopFacade& facade) const override;
};

class RemoveProductCommand final : public ICommand {
    int productId_;
    std::string warehouse_;
public:
    RemoveProductCommand(int productId, std::string warehouse = "main");
    std::string name() const override { return "remove product"; }
    std::string execute(ShopFacade& facade) const override;
};

class ShowProductsCommand final : public ICommand {
    std::string warehouse_;
    bool logSnapshot_;
public:
    explicit ShowProductsCommand(std::string warehouse = "main", bool logSnapshot = false);
    std::string name() const override { return logSnapshot_ ? "show warehouse" : "show products"; }
    std::string execute(ShopFacade& facade) const override;
};

class CreateOrderCommand final : public ICommand {
    std::string customerId_;
    std::string region_;
    std::vector<OrderItemSpec> items_;
    std::string deliveryName_;
    std::vector<DiscountSpec> discounts_;
public:
    CreateOrderCommand(std::string customerId,
                       std::string region,
                       std::vector<OrderItemSpec> items,
                       std::string deliveryName,
                       std::vector<DiscountSpec> discounts = {});
    std::string name() const override { return "create order"; }
    std::string execute(ShopFacade& facade) const override;
};

class ConfirmPaymentCommand final : public ICommand {
    int orderId_;
public:
    explicit ConfirmPaymentCommand(int orderId);
    std::string name() const override { return "confirm payment"; }
    std::string execute(ShopFacade& facade) const override;
};

class ShipOrderCommand final : public ICommand {
    int orderId_;
public:
    explicit ShipOrderCommand(int orderId);
    std::string name() const override { return "ship order"; }
    std::string execute(ShopFacade& facade) const override;
};

class DeliverOrderCommand final : public ICommand {
    int orderId_;
public:
    explicit DeliverOrderCommand(int orderId);
    std::string name() const override { return "deliver order"; }
    std::string execute(ShopFacade& facade) const override;
};

class CancelOrderCommand final : public ICommand {
    int orderId_;
public:
    explicit CancelOrderCommand(int orderId);
    std::string name() const override { return "cancel order"; }
    std::string execute(ShopFacade& facade) const override;
};

class ShowOrdersCommand final : public ICommand {
public:
    std::string name() const override { return "show orders"; }
    std::string execute(ShopFacade& facade) const override;
};

class ShowStatisticsCommand final : public ICommand {
public:
    std::string name() const override { return "show statistics"; }
    std::string execute(ShopFacade& facade) const override;
};

class ShowSettingsCommand final : public ICommand {
public:
    std::string name() const override { return "show settings"; }
    std::string execute(ShopFacade& facade) const override;
};

class ShowStatusCommand final : public ICommand {
public:
    std::string name() const override { return "status"; }
    std::string execute(ShopFacade& facade) const override;
};

class SetLoggerCommand final : public ICommand {
    std::string type_;
    std::string filePath_;
public:
    SetLoggerCommand(std::string type, std::string filePath = "");
    std::string name() const override { return "set_logger"; }
    bool shouldLogUserAction() const noexcept override { return false; }
    std::string execute(ShopFacade& facade) const override;
};

class SetFormatCommand final : public ICommand {
    std::string formatType_;
public:
    explicit SetFormatCommand(std::string formatType);
    std::string name() const override { return "set_format"; }
    bool shouldLogUserAction() const noexcept override { return false; }
    std::string execute(ShopFacade& facade) const override;
};

class HelpCommand final : public ICommand {
public:
    std::string name() const override { return "help"; }
    bool shouldLogUserAction() const noexcept override { return false; }
    std::string execute(ShopFacade& facade) const override;
};
