# Сквозной проект «Магазин и склад» (ЛР №1–4, C++17)

## 1. Язык, стандарт и модульная структура
* **Язык и стандарт:** C++17 (`g++ -std=c++17 -Wall -Wextra -Wpedantic -Werror`).
* **Новые модули ЛР №4 (подсистема логирования):**
  * `Logging.hpp` / `Logging.cpp` — `LogLevel`, структура `LogEvent` (с `LogEvent::getCurrentTimestamp()` в формате ISO-8601 и `operator<<`), интерфейсы `ILogFormatter` и `ILogger`, вспомогательный шаблон `streamToString<T>`.
  * `LogFormatters.hpp` / `LogFormatters.cpp` — паттерн **«Адаптер»**: `TextFormatter`, `JsonFormatter` (с экранированием спецсимволов), `CsvFormatter` (с заменой `;` и переводов строк на пробелы) и фабричный метод `createFormatter(type)`.
  * `Loggers.hpp` / `Loggers.cpp` — `ConsoleLogger`, `FileLogger` (идиома **RAII**, запрет копирования, проверка открытия и ошибок записи), `NullLogger`.
  * `LoggingProxy.hpp` / `LoggingProxy.cpp` — паттерн **«Прокси»** (`LoggingProxy`), динамически переключающий получателя (`console`, `file`, `null`) и формат (`text`, `json`, `csv`) в рантайме.
  * `ShopServices.hpp` / `ShopServices.cpp` — `PriceManager` (логирование изменений цен с источником `PRICE`) и `ErrorHandler` (логирование ошибок с уровнем `ERROR` и источником `ERROR`).
* **Сохранённая и развитая база ЛР №1–3:**
  * `Attributes.hpp/.cpp` — `Price` (целые копейки `std::int64_t`, `parseRubles`, округление `half-up`, `operator<<`), `Quantity`, `Weight`.
  * `Product.hpp/.cpp`, `ConcreteProducts.hpp/.cpp`, `ProductFactory.hpp/.cpp` — иерархия товаров, 6 фабрик, `clone()`, `transferTo()`, `operator<<` для `Product`.
  * `Warehouse.hpp/.cpp` — слотовый склад с правилом пяти, итераторами, логированием операций (`WAREHOUSE`) и `operator<<` для `Warehouse`.
  * `OrderSystem.hpp/.cpp` — `OrderItem`, `Order` (`operator<<`), `OrderManager` (логирование `ORDER`, `IOrderObserver`, лимит `5`, оборот/возвраты), `Delivery` (`describeTariff()`, `tariffFingerprint()`, `checkAvailable()`), `DeliveryProxy`, 4 стратегии `DiscountStrategy`.
  * `ShopMediator.hpp/.cpp` — `OrderMediator` (резервирование/списание/возврат, защитная проверка физического остатка при отгрузке, сверка суммы возврата).
  * `ShopFacade.hpp/.cpp` — `ShopFacade` (владеет `LoggingProxy`, передаёт `std::shared_ptr<ILogger>` в подсистемы, логирует `USER` и `ERROR` в `processInput`, динамически формирует настройки доставок).
  * `Commands.hpp/.cpp`, `CommandChain.hpp/.cpp` — 18 команд (включая `set_logger`, `set_format`, `show warehouse`, `status`, `change price`) и цепочка `ProductCommandHandler → OrderCommandHandler → LoggingCommandHandler → InfoCommandHandler`.
  * `main.cpp`, `README.md`, `.gitignore`.

---

## 2. Архитектура подсистемы логирования

```text
                      +-----------------------------------+
                      |           ShopFacade              |
                      |  std::shared_ptr<LoggingProxy>    |
                      |  std::shared_ptr<ILogger> logger_ |
                      +---------+--------+--------+-------+
                                |        |        |  (передаёт ILogger как зависимость)
          +---------------------+   +----+----+   +---------------------+
          v                         v         v                         v
   [Warehouse (WAREHOUSE)]   [OrderManager] [PriceManager]       [ErrorHandler]
                              (ORDER)        (PRICE)              (ERROR)
                                   \           |                   /
                                    \          |                  /
                                     v         v                 v
                                     +---------------------------+
                                     |      <<interface>>        |
                                     |         ILogger           |
                                     | + log(const LogEvent&)    |
                                     | + setFormatter(unique_ptr)|
                                     +-------------+-------------+
                                                   ^
            +------------------+-------------------+------------------+
            |                  |                   |                  |
   +--------+--------+ +-------+-------+ +---------+-------+ +--------+--------+
   |  LoggingProxy   | | ConsoleLogger | |   FileLogger    | |   NullLogger    |
   | - currentLogger | | - std::cout   | | - std::ofstream | | (пустая реал.)  |
   | - formatter     | | - formatter   | |   (RAII, !copy) | +-----------------+
   | + setLogger()   | +---------------+ +-----------------+
   | + setFormatter()|
   +--------+--------+
            | агрегирует std::unique_ptr<ILogFormatter>
            v
   +---------------------------+
   |      <<interface>>        |
   |       ILogFormatter       |
   | + format(const LogEvent&) |
   +-------------+-------------+
                 ^
       +---------+---------+
       |         |         |
[TextFormatter] [JsonFormatter] [CsvFormatter]
```

### Разделение `DeliveryProxy` и `LoggingProxy`
* `DeliveryProxy` (ЛР №2–3) отвечает исключительно за доставку, проверку доступности и кеширование тарифа (`tariffFingerprint`).
* `LoggingProxy` (ЛР №4) отвечает исключительно за маршрутизацию логов (получатель `console`/`file`/`null`) и формат (`text`/`json`/`csv`).
* Прокси не вызывают друг друга рекурсивно и не создают дублирующихся записей на один вызов; ошибки доставки при отказе логируются однократно через `ErrorHandler` в `ShopFacade::processInput`.

---

## 3. Паттерны и ключевые механизмы ЛР №4

### 3.1. Пять категорий событий (`LogEvent`)
| Источник (`source`) | Уровень | Где генерируется | Примеры |
| :--- | :--- | :--- | :--- |
| `USER` | `INFO` | `ShopFacade::processInput` | `add product ...`, `create order ...`, `change price ...`, `show warehouse`, `status` |
| `ORDER` | `INFO` | `OrderManager::commitOrder`, `onOrderStatusChanged` | создание заказа, `pending -> paid`, `paid -> shipped`, `paid -> cancelled (refund=...)` |
| `PRICE` | `INFO` | `PriceManager::changePrice` | `price change (main, user=manager): 999.99 RUB -> 850.00 RUB \| Product#5 ...` |
| `ERROR` | `ERROR` | `ErrorHandler::reportError` | отправка неоплаченного заказа, нехватка остатка, неподдерживаемый регион, неверный ввод |
| `WAREHOUSE` | `INFO` | `Warehouse` (`addProduct`, `removeById`, `changeProductStock`, `transferProductTo`) и `show warehouse` | приём товара, отгрузка заказа, списание/пополнение, перенос `main -> branch`, снимок склада |

### 3.2. Паттерн «Адаптер» (`ILogFormatter`)
* **`TextFormatter`:** `[2026-12-22T03:10:34] [INFO] [USER] add product ...`
* **`JsonFormatter`:** `{"timestamp":"2026-12-22T03:10:34","level":"INFO","source":"PRICE","message":"..."}` с полным экранированием `"`, `\`, `\n`, `\r`, `\t` и управляющих символов (`\u00XX`).
* **`CsvFormatter`:** `2026-12-22T03:10:34;INFO;WAREHOUSE;...` с заменой `;`, `\r` и `\n` внутри полей на пробелы (в каждой строке ровно 3 разделителя `;`).
* Фабричная функция `createFormatter("text" | "json" | "csv")` создаёт нужный форматтер по строковому имени.

### 3.3. Паттерн «Прокси» (`LoggingProxy`) и идиома RAII (`FileLogger`)
* `LoggingProxy` хранит `std::unique_ptr<ILogger> currentLogger_` и `std::unique_ptr<ILogFormatter> formatter_`. Метод `log(event)` форматирует событие через `formatter_->format(event)` и делегирует запись в `currentLogger_->writeFormatted(...)`.
* `setLogger` / `setLoggerFromString` и `setFormatter` / `setFormatterFromString` позволяют менять получателя и формат в рантайме без изменения кода `Warehouse`, `OrderManager`, `PriceManager` и `ErrorHandler`.
* **`FileLogger` (RAII):**
  * Открывает `std::ofstream` в конструкторе; если путь пуст или файл не открылся — бросает `std::runtime_error`.
  * Закрывает файл автоматически в деструкторе (включая раскрутку стека при исключении и замену логгера в `LoggingProxy::setLogger`).
  * Проверяет `!file_.good()` после каждой записи с `flush()`, выбрасывая `std::runtime_error` при ошибке записи.
  * Копирование явно запрещено (`= delete`, проверено `static_assert`).
* **Семантика присваивания C++:** присваивание объекта `Warehouse` (`whCopy = wh1`) выполняет глубокое копирование (независимое состояние), тогда как копирование `std::shared_ptr<LoggingProxy>` / `std::shared_ptr<ILogger>` разделяет владение одним прокси (переключение формата/логгера мгновенно действует для всех подсистем).

### 3.4. Перегрузка `operator<<` и использование в логировании
Определены операторы вывода в `std::ostream&` для:
* `Product` (`Product#4 "Galaxy S25" [cat=electronics, price=1000.00 RUB, qty=5, weight=0.18kg]`),
* `Order` (`Order #1 [Alice, SPB] status=pending delivery=courier ...`),
* `Warehouse` (`Warehouse[main] (2/20): Galaxy S25(#4)=5, Ultrabook Pro(#5)=3`),
* `Price` и `LogEvent`.

Подсистемы `Warehouse`, `OrderManager`, `PriceManager` и `ShopFacade` формируют сообщения логов непосредственно через `operator<<` (`std::ostringstream` / `streamToString`).

---

## 4. Доработки по замечаниям ЛР №3
1. В `OrderMediator::shipOrder` добавлена явная защитная проверка достаточности физического остатка по всем позициям резерва **до** смены статуса на `shipped`.
2. В `OrderMediator::cancelOrder` и `OrderManager::onOrderStatusChanged` добавлена явная сверка суммы возврата с `paidSnapshot_`, а команда `cancel order` выводит пользователю фактическую сумму возврата (`refund=...`).
3. В `ShopFacade::formatSettings` тарифы доставок формируются динамически из реальных объектов `Delivery::describeTariff()`.
4. В `ShopFacade::processInput` и `runLine` пустой/пробельный ввод корректно игнорируется без падения на `assert`.
5. В `main.cpp` добавлена настройка UTF-8 консоли Windows (`SetConsoleOutputCP(CP_UTF8)`).

---

## 5. Команды CLI (включая управление логированием)
```text
set_logger console
set_logger file <filepath>
set_logger null
set_format <text|json|csv>
status

add product <Type> "<Name>" <price_rub> <qty> <weight_kg> [warehouse=main]
change price <productId> <price_rub> [warehouse=main] [actor=admin]
set price <productId> <price_rub> [warehouse=main] [actor=admin]
change quantity <productId> <delta_int> [warehouse=main]
transfer product <productId> <fromWarehouse> <toWarehouse>
remove product <productId> [warehouse=main]
show warehouse [warehouse=main]
show products [warehouse=main]

create order "<customer>" <id>:<qty>[,<id>:<qty>...] <courier|pickup|postal> [region=SPB] [discounts]
confirm payment <orderId>
ship order <orderId>
deliver order <orderId>
cancel order <orderId>
show orders
show statistics
show settings
help
exit / quit
```

---

## 6. Сборка и запуск

### Сборка (C++17)
```bash
g++ -std=c++17 -Wall -Wextra -Wpedantic -Werror Logging.cpp LogFormatters.cpp Loggers.cpp LoggingProxy.cpp Attributes.cpp Product.cpp ConcreteProducts.cpp ProductFactory.cpp Warehouse.cpp OrderSystem.cpp ShopServices.cpp ShopMediator.cpp ShopFacade.cpp Commands.cpp CommandChain.cpp main.cpp -o shop_app.exe
```

### Запуск автоматических сценариев (регрессия ЛР №1–3 + unit-проверки и 4 сценария ЛР №4)
```bash
./shop_app.exe
```

### Запуск интерактивного CLI-режима
```bash
./shop_app.exe --interactive
```

---

## 7. Проверенные сценарии (`main.cpp`)
1. **Регрессия ЛР №1–3 и фиксы ревью:** `Price`, `Warehouse` (копирование, `transferTo`, `operator<<`), пустой ввод, динамические тарифы в `show settings`, возврат средств в `cancel order`.
2. **Unit-проверки ЛР №4:** `TextFormatter`, `JsonFormatter` (экранирование `"`, `\`, `\n`), `CsvFormatter` (замена `;` и `\n`), `static_assert` запрета копирования `FileLogger`, RAII-закрытие при исключении и при переключении файла в `LoggingProxy`, ошибки открытия и записи файла, различие `Warehouse` value-copy и `shared_ptr<LoggingProxy>`.
3. **Сценарий 1:** консольное логирование в текстовом формате (`set_logger console`, `set_format text`, `add product`, `create order` → логи `USER`, `WAREHOUSE`, `ORDER`).
4. **Сценарий 2:** логирование в файл `lab4_logs.json` в формате JSON (`set_logger file`, `set_format json`, `change price` → проверка содержимого файла на `USER` и `PRICE` с `old -> new` и `operator<<` товара).
5. **Сценарий 3:** логирование ошибок (отправка неоплаченного заказа, нехватка остатка, неподдерживаемый регион → `ERROR`), отключение через `set_logger null`, отмена заказа без логов, повторное включение `set_logger console`, `status` и полный цикл оплаты/отгрузки заказа.
6. **Сценарий 4:** переключение форматов на лету (`set_format csv` → `show warehouse`, `transfer product` → `set_format text` → `show warehouse`).
