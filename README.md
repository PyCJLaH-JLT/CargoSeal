# CargoSeal на FreeRTOS
Контроль контейнера експоната на Nucleo-C031C6 у режимах TRANSPORT та INSTALLED. Ядро FreeRTOS V10.6.2 обслуговує опитування і ввід-вивід. Повна конфігурація потребувала 29 948 Б Flash при бюджеті 28 672 Б. Випробування ядра виконано на окремих діагностичних образах.

[Конфігурація задач](docs/rtos-design.md) · [Карта результатів компонування](docs/metrics/lab4/build-result.json) · [Звіт](docs/lab4-report.pdf)

Для збірки виконайте `make build`, для хостових тестів — `make test`. За цієї конфігурації останній крок збірки завершується повідомленням лінкера про перевищення на 1276 Б.

[Вхід і виміри S3 суперциклу](docs/captures/lab4/observed-S3) · [Перевірка безперервності S2](docs/captures/lab4/observed-S2/capture/independent-validation.json) · [Діагностика ядра при 1000 Гц](docs/captures/lab4/bench1000)
