#include "shop.h"

#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

void check(bool condition, const std::string& message) {
    if (!condition) {
        throw std::runtime_error("Проверка не пройдена: " + message);
    }
    std::cout << "[OK] " << message << '\n';
}

void printCalculation(const std::string& title, const PricingContext& result) {
    std::cout << "\n--- " << title << " ---\n";
    std::cout << "Товары до скидки: " << result.goodsSubtotal.toString() << '\n';
    std::cout << "Скидка на товары: " << result.goodsDiscount.toString() << '\n';
    std::cout << "Товары к оплате: " << result.goodsAfterDiscounts.toString() << '\n';
    std::cout << "Доставка к оплате: " << result.deliveryCost.toString() << '\n';
    std::cout << "Cashback на бонусный счёт: " << result.cashback.toString() << '\n';
    if (!result.gifts.empty()) {
        std::cout << "Подарки:\n";
        for (const std::string& gift : result.gifts) {
            std::cout << "  - " << gift << '\n';
        }
    }
    std::cout << "ИТОГО: " << result.total.toString() << '\n';
}

class ConsoleOrderObserver final : public IOrderObserver {
public:
    void onOrderStatusChanged(const OrderStatusEvent& event) override {
        ++notifications;
        std::cout << "[OBSERVER] Заказ " << event.orderId << ": "
                  << statusToString(event.oldStatus) << " -> "
                  << statusToString(event.newStatus) << '\n';
    }

    int notifications = 0;
};

} // namespace

int main() {
    try {
        std::cout << "Лабораторная работа №2. Магазин и склад\n";
        std::cout << "C++17 | Валюта: RUB | Денежная точность: 1 копейка\n\n";

        // Каталог использует общий Product и сохраняет полиморфную иерархию товаров.
        ProductCatalog catalog;
        catalog.add(std::make_unique<ElectronicsProduct>(
            1, "Ноутбук", Price::fromRubles(75000), Quantity(8), Weight::fromKilograms(2.5)));
        catalog.add(std::make_unique<ElectronicsProduct>(
            2, "Мышь", Price::fromRubles(2500), Quantity(40), Weight::fromKilograms(0.2)));
        catalog.add(std::make_unique<BookProduct>(
            3, "Книга по C++", Price::fromRubles(1200), Quantity(25), Weight::fromKilograms(0.5)));
        catalog.add(std::make_unique<Product>(
            4, "Гантель", "Спорт", Price::fromRubles(1800), Quantity(10), Weight::fromKilograms(11.0)));
        catalog.add(std::make_unique<Product>(
            5, "Тренажёр", "Спорт", Price::fromRubles(12000), Quantity(2), Weight::fromKilograms(21.0)));

        // Журнал обращений прокси — простой приёмник сообщений, а не отдельный LoggingProxy.
        std::vector<std::string> deliveryLog;
        auto logger = [&deliveryLog](const std::string& message) {
            deliveryLog.push_back(message);
            std::cout << "[DELIVERY LOG] " << message << '\n';
        };

        auto courier = std::make_shared<DeliveryProxy>(
            std::make_shared<CourierDelivery>(), logger);
        auto pickup = std::make_shared<DeliveryProxy>(
            std::make_shared<PickupDelivery>(), logger);
        auto postal = std::make_shared<DeliveryProxy>(
            std::make_shared<PostalDelivery>(), logger);

        OrderManager manager(catalog, 5);

        // 1. Три способа доставки на допустимой массе.
        const std::string courierOrderId = manager.createOrder("client-courier", Region::SaintPetersburg);
        manager.addItem(courierOrderId, 1, 1); // 2,5 кг
        manager.setDelivery(courierOrderId, courier);
        Order* courierOrder = manager.findOrder(courierOrderId);
        check(courierOrder != nullptr, "менеджер создаёт заказ и находит его по ID");
        check(courier->isAvailable(*courierOrder), "курьер доступен для заказа массой 2,5 кг в Санкт-Петербурге");
        std::cout << "Курьер: " << courier->getEstimatedTime() << '\n';
        const Price courierFirst = courier->getCost(*courierOrder);
        const Price courierSecond = courier->getCost(*courierOrder);
        check(courierFirst == Price::fromRubles(500) && courierSecond == courierFirst,
              "курьерская доставка стоит 500 рублей; повторный запрос возвращает ту же цену");

        const std::string pickupOrderId = manager.createOrder("client-pickup", Region::SaintPetersburg);
        manager.addItem(pickupOrderId, 3, 1);
        manager.setDelivery(pickupOrderId, pickup);
        Order* pickupOrder = manager.findOrder(pickupOrderId);
        check(pickup->isAvailable(*pickupOrder), "самовывоз доступен в Санкт-Петербурге");
        check(pickup->getCost(*pickupOrder) == Price::zero(), "самовывоз стоит 0 рублей");
        std::cout << "Самовывоз: " << pickup->getEstimatedTime() << '\n';

        const std::string postalOrderId = manager.createOrder("client-postal", Region::Other);
        manager.addItem(postalOrderId, 2, 2); // 0,4 кг
        manager.setDelivery(postalOrderId, postal);
        Order* postalOrder = manager.findOrder(postalOrderId);
        check(postal->isAvailable(*postalOrder), "почта доступна для заказа массой 0,4 кг в другом регионе РФ");
        check(postal->getCost(*postalOrder) == Price::fromRubles(200), "почтовая доставка стоит 200 рублей");
        std::cout << "Почта: " << postal->getEstimatedTime() << '\n';

        // 2. Кеш зависит от массы и региона; изменение массы создаёт новый ключ.
        manager.addItem(courierOrderId, 2, 1); // суммарная масса стала 2,7 кг
        const Price afterWeightChange = courier->getCost(*courierOrder);
        check(afterWeightChange == Price::fromRubles(500) && courier->cacheSize() >= 2,
              "изменение массы заказа приводит к новому расчёту, а не к неверному cache hit");

        // 3. Отказ по региону и массе. Отказ не переводит заказ в другой статус.
        const std::string unsupportedOrderId = manager.createOrder("client-unsupported", Region::Other);
        manager.addItem(unsupportedOrderId, 3, 1);
        manager.setDelivery(unsupportedOrderId, courier);
        Order* unsupportedOrder = manager.findOrder(unsupportedOrderId);
        bool regionRejected = false;
        try {
            (void)courier->getCost(*unsupportedOrder);
        } catch (const std::runtime_error&) {
            regionRejected = true;
        }
        check(regionRejected && unsupportedOrder->status() == OrderStatus::Pending,
              "Proxy отказывает при неподдерживаемом регионе без изменения статуса заказа");

        const std::string heavyPostalOrderId = manager.createOrder("client-heavy-post", Region::Moscow);
        manager.addItem(heavyPostalOrderId, 4, 1); // 11 кг
        manager.setDelivery(heavyPostalOrderId, postal);
        Order* heavyPostalOrder = manager.findOrder(heavyPostalOrderId);
        bool weightRejected = false;
        try {
            (void)postal->getCost(*heavyPostalOrder);
        } catch (const std::runtime_error&) {
            weightRejected = true;
        }
        check(weightRejected && heavyPostalOrder->status() == OrderStatus::Pending,
              "Proxy отказывает при превышении лимита почты 10 кг");

        // Дополнительная проверка ограничения курьера 20 кг.
        const std::string heavyCourierOrderId = manager.createOrder("client-heavy-courier", Region::Moscow);
        manager.addItem(heavyCourierOrderId, 5, 1); // 21 кг
        manager.setDelivery(heavyCourierOrderId, courier);
        Order* heavyCourierOrder = manager.findOrder(heavyCourierOrderId);
        check(!courier->isAvailable(*heavyCourierOrder), "курьер недоступен при массе более 20 кг");

        // 4. Четыре отдельные акции: процентная скидка, cashback, бесплатная доставка, подарок.
        const std::string percentId = manager.createOrder("client-percent", Region::SaintPetersburg);
        manager.addItem(percentId, 2, 1);
        manager.setDelivery(percentId, pickup);
        manager.applyPromotion(percentId, std::make_shared<PercentageDiscount>(1000)); // 10%
        printCalculation("Акция 1. Скидка 10% только на товары", manager.findOrder(percentId)->calculate());

        const std::string cashbackId = manager.createOrder("client-cashback", Region::SaintPetersburg);
        manager.addItem(cashbackId, 2, 1);
        manager.setDelivery(cashbackId, pickup);
        manager.applyPromotion(cashbackId, std::make_shared<CashbackPromotion>(500)); // 5%
        const PricingContext cashbackResult = manager.findOrder(cashbackId)->calculate();
        printCalculation("Акция 2. Cashback 5% отдельным бонусом", cashbackResult);
        check(cashbackResult.total == Price::fromRubles(2500) &&
              cashbackResult.cashback == Price::fromRubles(125),
              "cashback не уменьшает сумму оплаты и считается от цены товаров");

        const std::string freeDeliveryId = manager.createOrder("client-free-delivery", Region::SaintPetersburg);
        manager.addItem(freeDeliveryId, 2, 1);
        manager.setDelivery(freeDeliveryId, courier);
        manager.applyPromotion(freeDeliveryId, std::make_shared<FreeDeliveryPromotion>());
        const PricingContext freeDeliveryResult = manager.findOrder(freeDeliveryId)->calculate();
        printCalculation("Акция 3. Бесплатная доставка", freeDeliveryResult);
        check(freeDeliveryResult.goodsAfterDiscounts == Price::fromRubles(2500) &&
              freeDeliveryResult.deliveryCost == Price::zero(),
              "бесплатная доставка обнуляет только стоимость доставки");

        const std::string giftId = manager.createOrder("client-gift", Region::SaintPetersburg);
        manager.addItem(giftId, 2, 1);
        manager.setDelivery(giftId, pickup);
        manager.applyPromotion(giftId, std::make_shared<GiftPromotion>("Коврик для мыши"));
        const PricingContext giftResult = manager.findOrder(giftId)->calculate();
        printCalculation("Акция 4. Подарок без второй оплаты", giftResult);
        check(giftResult.gifts.size() == 1 && giftResult.total == Price::fromRubles(2500),
              "подарок отображается отдельно и не увеличивает сумму заказа");

        // Повторный расчёт не накапливает скидку, cashback или подарки.
        const PricingContext giftResultAgain = manager.findOrder(giftId)->calculate();
        check(giftResultAgain.gifts.size() == 1 && giftResultAgain.total == giftResult.total,
              "повторный расчёт не дублирует подарок и не меняет итог");

        // 5. Совместное применение акций. Зафиксирован порядок их выполнения.
        const std::string combinedId = manager.createOrder("client-combined", Region::SaintPetersburg);
        manager.addItem(combinedId, 1, 1);
        manager.addItem(combinedId, 2, 2);
        manager.setDelivery(combinedId, courier);
        Order* combinedOrder = manager.findOrder(combinedId);
        check(combinedOrder->applyPromotion(std::make_shared<PercentageDiscount>(1000)),
              "к заказу добавляется процентная скидка");
        check(combinedOrder->applyPromotion(std::make_shared<CashbackPromotion>(500)),
              "к заказу добавляется cashback");
        check(combinedOrder->applyPromotion(std::make_shared<FreeDeliveryPromotion>()),
              "к заказу добавляется бесплатная доставка");
        check(combinedOrder->applyPromotion(std::make_shared<GiftPromotion>("Коврик для мыши")),
              "к заказу добавляется подарок");
        check(!combinedOrder->applyPromotion(std::make_shared<PercentageDiscount>(500)),
              "одна и та же акция не добавляется в заказ повторно");
        const PricingContext combinedResult = combinedOrder->calculate();
        printCalculation("Совместное применение четырёх акций", combinedResult);
        check(combinedResult.goodsSubtotal == Price::fromRubles(80000) &&
              combinedResult.goodsAfterDiscounts == Price::fromRubles(72000) &&
              combinedResult.cashback == Price::fromRubles(3600) &&
              combinedResult.deliveryCost == Price::zero() &&
              combinedResult.total == Price::fromRubles(72000),
              "совместный расчёт выполняется в порядке скидка -> cashback -> доставка -> подарок");

        // 6. Observer, однократная оплата и фиксация цены.
        const std::string payId = manager.createOrder("client-pay", Region::SaintPetersburg);
        manager.addItem(payId, 2, 2);
        manager.setDelivery(payId, pickup);
        manager.applyPromotion(payId, std::make_shared<CashbackPromotion>(500));
        Order* payOrder = manager.findOrder(payId);

        ConsoleOrderObserver consoleObserver;
        check(payOrder->subscribe(consoleObserver), "Observer подписывается на события заказа");
        check(!payOrder->subscribe(consoleObserver), "повторная подписка одного Observer не дублируется");

        const Price beforePayment = payOrder->calculate().total;
        check(manager.payOrder(payId), "первая оплата переводит заказ из pending в paid");
        check(!manager.payOrder(payId), "повторная оплата не создаёт второй платёж");
        check(consoleObserver.notifications == 1, "Observer получает одно уведомление о реальной смене статуса");
        check(manager.bonusBalance("client-pay") == Price::fromRubles(250),
              "cashback после оплаты начисляется на отдельный бонусный счёт");

        // Изменяем цену в каталоге после оплаты. В заказе остаётся снимок старой цены.
        catalog.find(2)->setPrice(Price::fromRubles(9999));
        check(payOrder->calculate().total == beforePayment && payOrder->paidAmount() == beforePayment,
              "после оплаты сумма заказа не зависит от изменения цены в каталоге");

        check(payOrder->unsubscribe(consoleObserver), "Observer может отписаться от заказа");
        manager.shipOrder(payId);
        manager.shipOrder(payId); // повтор того же статуса не создаёт события
        manager.deliverOrder(payId);
        manager.deliverOrder(payId);
        check(consoleObserver.notifications == 1,
              "после отписки Observer не получает новые уведомления");

        // 7. Отмена уже оплаченного, но ещё не отправленного заказа: возврат учитывается один раз.
        const std::string refundId = manager.createOrder("client-refund", Region::SaintPetersburg);
        manager.addItem(refundId, 3, 1);
        manager.setDelivery(refundId, pickup);
        check(manager.payOrder(refundId), "заказ для сценария возврата успешно оплачен");
        const Price refundAmount = manager.findOrder(refundId)->paidAmount();
        manager.cancelOrder(refundId);
        manager.cancelOrder(refundId);
        check(manager.findOrder(refundId)->status() == OrderStatus::Cancelled,
              "оплаченный заказ можно отменить до отправки");
        check(manager.statistics().refunds == refundAmount,
              "повторная отмена не удваивает сумму возврата");

        // 8. Лимит активных заказов (5), отмена освобождает место.
        std::vector<std::string> limitOrders;
        for (int i = 0; i < 5; ++i) {
            limitOrders.push_back(manager.createOrder("limit-client", Region::SaintPetersburg));
        }
        check(manager.activeOrdersFor("limit-client") == 5,
              "менеджер допускает не более пяти активных заказов одного клиента");
        bool limitRejected = false;
        try {
            (void)manager.createOrder("limit-client", Region::SaintPetersburg);
        } catch (const std::runtime_error&) {
            limitRejected = true;
        }
        check(limitRejected, "шестой активный заказ отклоняется");
        manager.cancelOrder(limitOrders.front());
        const std::string orderAfterCancel = manager.createOrder("limit-client", Region::SaintPetersburg);
        check(!orderAfterCancel.empty() && manager.activeOrdersFor("limit-client") == 5,
              "отмена освобождает лимит и позволяет создать новый заказ");

        // Итоговая статистика менеджера.
        const OrderStatistics stats = manager.statistics();
        std::cout << "\n========== СТАТИСТИКА ORDER MANAGER ==========\n";
        std::cout << "Всего заказов: " << stats.totalOrders << '\n';
        std::cout << "Уникальных клиентов: " << stats.uniqueCustomers << '\n';
        std::cout << "Активных заказов: " << stats.activeOrders << '\n';
        std::cout << "Валовый оплаченный оборот: " << stats.grossTurnover.toString() << '\n';
        std::cout << "Возвраты: " << stats.refunds.toString() << '\n';
        std::cout << "Чистый оборот: " << stats.netTurnover.toString() << '\n';
        std::cout << "Бонусный счёт client-pay: " << manager.bonusBalance("client-pay").toString() << '\n';
        std::cout << "=============================================\n";

        check(stats.uniqueCustomers > 0 && stats.totalOrders >= 10,
              "менеджер считает клиентов и созданные заказы");
        check(!deliveryLog.empty(), "DeliveryProxy записывает расчёт, cache hit и отказ");

        std::cout << "\nВсе демонстрационные проверки завершились успешно.\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "ОШИБКА: " << error.what() << '\n';
        return 1;
    }
}
