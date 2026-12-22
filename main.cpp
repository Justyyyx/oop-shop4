#include "CommandChain.hpp"
#include "LoggingProxy.hpp"
#include "OrderSystem.hpp"
#include "ProductFactory.hpp"
#include "ShopFacade.hpp"
#include "Warehouse.hpp"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#ifdef ERROR
#undef ERROR
#endif
#endif

// Compile-time проверка запрета независимого копирования RAII-владельца файла
static_assert(!std::is_copy_constructible_v<FileLogger>, "FileLogger must not be copy-constructible");
static_assert(!std::is_copy_assignable_v<FileLogger>, "FileLogger must not be copy-assignable");

namespace {

template <typename ExType = std::exception, typename Fn>
bool expectThrows(Fn&& fn, const std::string& label) {
    try {
        fn();
    } catch (const std::exception& ex) {
        if (dynamic_cast<const ExType*>(&ex) != nullptr) {
            std::cout << "  [OK expected error] " << label << ": " << ex.what() << "\n";
            return true;
        }
        std::cerr << "  [FAIL wrong exception type] " << label << ": " << ex.what() << "\n";
        return false;
    }
    std::cerr << "  [FAIL] Expected exception for: " << label << "\n";
    return false;
}

std::vector<std::string> readLines(const std::string& path) {
    std::ifstream in(path);
    if (!in.is_open()) {
        throw std::runtime_error("Failed to open file for reading: " + path);
    }
    std::vector<std::string> lines;
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        lines.push_back(line);
    }
    return lines;
}

struct AuditObserver final : IOrderObserver {
    std::string label;
    std::vector<OrderEvent> events;

    explicit AuditObserver(std::string lbl) : label(std::move(lbl)) {}

    void onOrderStatusChanged(const OrderEvent& event) override {
        events.push_back(event);
    }
};

std::string runLine(const CommandParser& parser, ShopFacade& facade, const std::string& line) {
    std::cout << "  > " << line << "\n";
    std::string out = facade.processInput(line, parser);
    if (out.empty()) {
        std::cout << "    (empty input ignored)\n";
    } else {
        std::cout << "    " << out << "\n";
    }
    return out;
}

void runLab1To3Regression() {
    std::cout << "\n================ LAB 1-3 REGRESSION & REVIEW FIXES ================\n";

    // 1. Атрибуты и парсер цен
    assert(expectThrows([] { (void)Price::fromKopecks(-1); }, "negative Price"));
    assert(Price::fromKopecks(105).percentHalfUp(10) == Price::fromKopecks(11));
    assert(Price::parseRubles("1250.50") == Price::fromKopecks(125050));

    // 2. Склад, фабрики, operator<<, семантика присваивания C++ (глубокая копия vs копия shared_ptr)
    Warehouse wh1(4, "main");
    SmartphoneFactory phoneF;
    LaptopFactory laptopF;
    auto p1 = phoneF.createProduct("Galaxy S25", Price::fromRubles(50000), Quantity(5), Weight(0.20));
    auto p2 = laptopF.createProduct("ThinkPad X1", Price::fromRubles(120000), Quantity(3), Weight(1.40));
    const int p1Id = p1->getId();
    const int p2Id = p2->getId();
    wh1.addProduct(std::move(p1));
    wh1.addProduct(std::move(p2));

    // Проверка operator<< для Product и Warehouse
    const std::string prodStr = streamToString(*wh1.findById(p1Id));
    assert(prodStr.find("Galaxy S25") != std::string::npos);
    assert(prodStr.find("50000.00 RUB") != std::string::npos);
    const std::string whStr = streamToString(wh1);
    assert(whStr.find("Warehouse[main]") != std::string::npos);

    // Присваивание объекта C++ (Warehouse) -> независимая глубокая копия
    Warehouse whCopy(2, "copy");
    whCopy = wh1;
    whCopy.findById(p1Id)->setPrice(Price::fromRubles(40000));
    assert(wh1.findById(p1Id)->getPrice() == Price::fromRubles(50000));

    // Перенос transferTo между складами
    Warehouse branchWh(2, "branch");
    wh1.findById(p2Id)->transferTo(branchWh);
    assert(wh1.findById(p2Id) == nullptr && branchWh.findById(p2Id) != nullptr);

    // 3. Проверка пустого ввода (фикс замечания #4 ЛР3), динамических настроек (#3), возврата (#2)
    ShopFacade facade(10, 5, 5);
    CommandParser parser;
    assert(runLine(parser, facade, "   \t  ").empty());

    // Динамические настройки доставки в formatSettings (фикс #3 ЛР3)
    facade.getCourierDeliveryRaw()->updateTariff(Price::fromRubles(650), "v2");
    assert(facade.formatSettings().find("650.00 RUB") != std::string::npos);
    facade.getCourierDeliveryRaw()->updateTariff(Price::fromRubles(500), "v1");
    assert(facade.formatSettings().find("500.00 RUB") != std::string::npos);

    // Проверка возврата в выводе cancel order (фикс #2 ЛР3) и резервов
    runLine(parser, facade, "add product Smartphone \"TestPhone\" 1000.00 3 0.20");
    int testPhoneId = facade.getMainWarehouse().begin()->getId();
    runLine(parser, facade, "create order \"Ivan\" " + std::to_string(testPhoneId) + ":2 courier SPB percent:10");
    runLine(parser, facade, "confirm payment 1");
    const std::string cancelOut = runLine(parser, facade, "cancel order 1");
    assert(cancelOut.find("refund=2300.00 RUB") != std::string::npos);
    assert(facade.getMediator().availableQuantity(testPhoneId) == 3);
    assert(facade.getOrderManager().netTurnover() == Price::fromKopecks(0));

    std::cout << "  [OK] Lab 1-3 regression and all review fixes passed.\n";
}

void runLab4LoggingUnitChecks() {
    std::cout << "\n================ LAB 4 UNIT CHECKS (FORMATTERS, RAII, PROXY, ERRORS) ================\n";

    // 1. Форматтеры: Text, JSON (с экранированием), CSV (с заменой ';' и '\n')
    LogEvent specialEvent(
        LogLevel::WARNING,
        "USER;SRC\n1",
        "Quote \"hello\" \\ path\nline2;col2",
        "2026-12-22T10:00:00");

    auto textFmt = createFormatter("text");
    auto jsonFmt = createFormatter("json");
    auto csvFmt = createFormatter("csv");

    const std::string textOut = textFmt->format(specialEvent);
    assert(textOut.find("[2026-12-22T10:00:00] [WARNING]") == 0);

    const std::string jsonOut = jsonFmt->format(specialEvent);
    assert(jsonOut.find("\"timestamp\":\"2026-12-22T10:00:00\"") != std::string::npos);
    assert(jsonOut.find("\\\"hello\\\"") != std::string::npos);
    assert(jsonOut.find("\\\\ path\\nline2;col2") != std::string::npos);

    const std::string csvOut = csvFmt->format(specialEvent);
    // В CSV-строке должно быть ровно 3 разделителя ';' (4 поля) и ни одного '\n'
    int semicolons = 0;
    for (char c : csvOut) {
        assert(c != '\n' && c != '\r');
        if (c == ';') ++semicolons;
    }
    assert(semicolons == 3);
    std::cout << "  [OK] Text, JSON (escaped) and CSV (sanitized) formatters verified.\n";

    // 2. Копирование shared_ptr<LoggingProxy> разделяет состояние (в отличие от значения Warehouse)
    auto sharedProxyA = std::make_shared<LoggingProxy>(
        std::make_unique<NullLogger>(), std::make_unique<TextFormatter>());
    std::shared_ptr<LoggingProxy> sharedProxyB = sharedProxyA;
    sharedProxyA->setFormatterFromString("json");
    assert(sharedProxyB->formatterName() == "json");
    std::cout << "  [OK] Shared pointer proxy vs C++ value copy semantics verified.\n";

    // 3. RAII FileLogger: гарантированное закрытие при успехе, при исключении и при смене логгера
    const std::string raiiPath = "lab4_raii_test.log";
    std::remove(raiiPath.c_str());
    try {
        FileLogger fl(raiiPath, std::make_unique<TextFormatter>(), std::ios::out | std::ios::trunc);
        assert(fl.isOpen());
        fl.log(LogEvent(LogLevel::INFO, "WAREHOUSE", "before exception", "2026-12-22T10:01:00"));
        throw std::runtime_error("simulated scope exit");
    } catch (const std::runtime_error&) {
        // Деструктор FileLogger уже отработал и закрыл файл
    }
    const auto raiiLines = readLines(raiiPath);
    assert(raiiLines.size() == 1 && raiiLines[0].find("before exception") != std::string::npos);
    std::remove(raiiPath.c_str());

    // 4. Ошибка открытия файла и ошибка записи
    assert(expectThrows<std::runtime_error>([] {
        FileLogger bad("/nonexistent_dir_lab4_xyz/cannot_open.log");
    }, "FileLogger invalid path open error"));

    const std::string errPath = "lab4_write_err_test.log";
    std::remove(errPath.c_str());
    {
        FileLogger fl(errPath, std::make_unique<TextFormatter>(), std::ios::out | std::ios::trunc);
        fl.simulateWriteFailureForTest();
        assert(expectThrows<std::runtime_error>([&] {
            fl.log(LogEvent(LogLevel::ERROR, "ERROR", "must fail"));
        }, "FileLogger write error detection"));
    }
    std::remove(errPath.c_str());

    // 5. Закрытие старого файлового логгера при смене на другой файл через LoggingProxy
    const std::string fileA = "lab4_switch_a.log";
    const std::string fileB = "lab4_switch_b.log";
    std::remove(fileA.c_str());
    std::remove(fileB.c_str());
    {
        LoggingProxy proxy(std::make_unique<FileLogger>(fileA, std::make_unique<TextFormatter>(),
                                                        std::ios::out | std::ios::trunc),
                           std::make_unique<TextFormatter>());
        proxy.log(LogEvent(LogLevel::INFO, "USER", "written to A"));
        proxy.setLogger(std::make_unique<FileLogger>(fileB, std::make_unique<TextFormatter>(),
                                                     std::ios::out | std::ios::trunc));
        // На этом этапе fileA уже закрыт деструктором старого FileLogger
        proxy.log(LogEvent(LogLevel::INFO, "USER", "written to B"));
        proxy.setLoggerFromString("null");
    }
    assert(readLines(fileA).size() == 1);
    assert(readLines(fileB).size() == 1);
    std::remove(fileA.c_str());
    std::remove(fileB.c_str());
    std::cout << "  [OK] RAII FileLogger close on normal exit, exception, and proxy switch verified.\n";
}

void runLab4DemoScenarios() {
    std::cout << "\n================ LAB 4 DEMO SCENARIOS ================\n";

    const std::string jsonLogFile = "lab4_logs.json";
    std::remove(jsonLogFile.c_str());

    ShopFacade facade(20, 10, 5);
    CommandParser parser;

    // ------------------------------------------------------------------------
    // Сценарий 1: Логирование в консоль в текстовом формате (USER, WAREHOUSE, ORDER)
    // ------------------------------------------------------------------------
    std::cout << "\n--- Scenario 1: Console logging in TEXT format ---\n";
    runLine(parser, facade, "set_logger console");
    runLine(parser, facade, "set_format text");
    runLine(parser, facade, "add product Smartphone \"Galaxy S25\" 1000.00 5 0.18");
    runLine(parser, facade, "add product Laptop \"Ultrabook Pro\" 999.99 3 1.50");

    int phoneId = 0, laptopId = 0;
    for (const auto& p : facade.getMainWarehouse()) {
        if (p.getName() == "Galaxy S25") phoneId = p.getId();
        if (p.getName() == "Ultrabook Pro") laptopId = p.getId();
    }
    assert(phoneId > 0 && laptopId > 0);

    runLine(parser, facade,
            "create order \"Alice\" " + std::to_string(phoneId) + ":2 courier SPB percent:10");

    // ------------------------------------------------------------------------
    // Сценарий 2: Логирование в файл в формате JSON (USER + PRICE)
    // ------------------------------------------------------------------------
    std::cout << "\n--- Scenario 2: File logging in JSON format (lab4_logs.json) ---\n";
    runLine(parser, facade, "set_logger file " + jsonLogFile);
    runLine(parser, facade, "set_format json");
    runLine(parser, facade, "change price " + std::to_string(laptopId) + " 850.00 main manager");

    // Переключаемся обратно на консоль (старый FileLogger закрывается по RAII) и проверяем JSON-файл
    runLine(parser, facade, "set_logger console");
    const auto jsonLines = readLines(jsonLogFile);
    assert(jsonLines.size() == 2);
    assert(jsonLines[0].find("\"source\":\"USER\"") != std::string::npos);
    assert(jsonLines[1].find("\"source\":\"PRICE\"") != std::string::npos);
    assert(jsonLines[1].find("999.99 RUB -> 850.00 RUB") != std::string::npos);
    assert(jsonLines[1].find("user=manager") != std::string::npos);
    std::cout << "  [OK] Verified " << jsonLogFile << " (" << jsonLines.size() << " JSON lines):\n";
    for (const auto& jl : jsonLines) {
        std::cout << "    FILE: " << jl << "\n";
    }

    // ------------------------------------------------------------------------
    // Сценарий 3: Логирование ошибок, отключение (NullLogger) и повторное включение
    // ------------------------------------------------------------------------
    std::cout << "\n--- Scenario 3: Error logging, NullLogger disable & re-enable ---\n";
    runLine(parser, facade, "set_format text");
    // Ошибка 1: отправка неоплаченного заказа #1
    assert(expectThrows<std::logic_error>([&] {
        runLine(parser, facade, "ship order 1");
    }, "ship unpaid order logs ERROR"));
    // Ошибка 2: недостаток товара на складе
    assert(expectThrows<std::runtime_error>([&] {
        runLine(parser, facade, "create order \"Bob\" " + std::to_string(phoneId) + ":99 courier SPB");
    }, "insufficient stock logs ERROR"));
    // Ошибка 3: неподдерживаемый регион доставки
    assert(expectThrows<std::domain_error>([&] {
        runLine(parser, facade, "create order \"Bob\" " + std::to_string(phoneId) + ":1 courier MARS");
    }, "unsupported delivery region logs ERROR"));

    // Переключаемся в NullLogger: отмена выполняется, но логи не пишутся
    runLine(parser, facade, "set_logger null");
    runLine(parser, facade, "cancel order 1");
    assert(facade.getOrderManager().findById(1)->getStatus() == OrderStatus::Cancelled);

    // Включаем консоль обратно и проверяем status + оплату/отгрузку нового заказа (ORDER + WAREHOUSE)
    runLine(parser, facade, "set_logger console");
    runLine(parser, facade, "status");
    runLine(parser, facade, "create order \"Clara\" " + std::to_string(phoneId) + ":1 courier SPB");
    runLine(parser, facade, "confirm payment 2");
    runLine(parser, facade, "ship order 2");

    // ------------------------------------------------------------------------
    // Сценарий 4: Переключение форматов на лету (CSV -> TEXT) + show warehouse + transfer/ship
    // ------------------------------------------------------------------------
    std::cout << "\n--- Scenario 4: On-the-fly format switching (CSV -> TEXT) ---\n";
    runLine(parser, facade, "set_format csv");
    runLine(parser, facade, "show warehouse");

    // Также покажем операцию переноса между складами в CSV-формате
    runLine(parser, facade, "transfer product " + std::to_string(laptopId) + " main branch");
    runLine(parser, facade, "transfer product " + std::to_string(laptopId) + " branch main");

    runLine(parser, facade, "set_format text");
    runLine(parser, facade, "show warehouse");

    // Проверим operator<< для Order напрямую
    const std::string orderStr = streamToString(*facade.getOrderManager().findById(1));
    assert(orderStr.find("Order #1") != std::string::npos);
    assert(orderStr.find("status=cancelled") != std::string::npos);

    std::remove(jsonLogFile.c_str());
    std::cout << "  [OK] All 4 Lab 4 demo scenarios passed.\n";
}

void runInteractiveLoop() {
    ShopFacade facade(20, 10, 5);
    facade.setLogger("console");
    facade.setLogFormat("text");
    CommandParser parser;

    std::cout << "Interactive Shop CLI (Lab 4 Logging enabled: console/text).\n"
              << "Type 'help' for commands, 'exit' to quit.\n";
    std::string line;
    while (true) {
        std::cout << "shop> " << std::flush;
        if (!std::getline(std::cin, line)) {
            break;
        }
        if (line == "exit" || line == "quit") {
            std::cout << "Bye!\n";
            break;
        }
        try {
            const std::string out = facade.processInput(line, parser);
            if (!out.empty()) {
                std::cout << out << "\n";
            }
        } catch (const UnknownCommandError& ex) {
            std::cout << "[Unknown command] " << ex.what() << "\n";
        } catch (const InvalidArgumentsError& ex) {
            std::cout << "[Invalid arguments] " << ex.what() << "\n";
        } catch (const std::exception& ex) {
            std::cout << "[Execution error] " << ex.what() << "\n";
        }
    }
}

} // namespace

int main(int argc, char* argv[]) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif
    try {
        if (argc > 1 && (std::string(argv[1]) == "--interactive" || std::string(argv[1]) == "-i")) {
            runInteractiveLoop();
            return 0;
        }

        runLab1To3Regression();
        runLab4LoggingUnitChecks();
        runLab4DemoScenarios();
        std::cout << "\nALL LAB 1-4 SCENARIOS, RAII CHECKS AND ASSERTIONS PASSED SUCCESSFULLY.\n"
                  << "Tip: run with --interactive (-i) for interactive CLI mode.\n";
    } catch (const std::exception& ex) {
        std::cerr << "Unhandled error: " << ex.what() << "\n";
        return 1;
    }
    return 0;
}
