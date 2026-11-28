# CargoSeal · ЛР5

Контейнер експоната на Nucleo-C031C6. Ядро FreeRTOS V10.6.2 (MIT), QP/C v8.1.6, ревізія `1a078e8ff21e36ab7c3a2b98a09e43712f18ec9e`. QP/C доступний за GPL-3.0-or-later або комерційною ліцензією Quantum Leaps. Вихідні тексти й умови містяться в `firmware/Middlewares`.

`make build` збирає повний CargoSeal для STM32C031C6. Для компіляції потрібен образ `cargoseal-build:lab2` з ARM GCC 10.3.1. Його рецепт у `docker/Dockerfile`. У конфігурації `cs5-715e55e2ea38` лінкер повідомляє 33 544/28 672 Б Flash, 12 136/12 288 Б RAM. Продуктового ELF немає. Окремий тест порту збирається з каталогу firmware командою `make -f ../tests/ao/probe.mk probe` у цьому ж образі.

`make test` запускає тести компонентів, сумісності та трьох активних об’єктів. Для останніх використовується Linux-контейнер з моделлю регістрів, черг та носія. Тест перевіряє реальні обробники QP/C. Він не вимірює продуктивність MCU.

- [Правила режимів, пороги та строки](docs/PRD.md)
- [Активні об’єкти](docs/qp-design.md)
- [Зіставлення реалізацій](docs/comparison.md)
- [Звіт](docs/lab5-report.pdf)

З Git-копії спочатку виконайте `git submodule update --init firmware/Middlewares/qpc` і `docker build -t cargoseal-build:lab2 docker`. [Журнали й карта компонування](docs/metrics/lab5/) · [Звіт і дані для перевірки](docs/lab5-report.md).
