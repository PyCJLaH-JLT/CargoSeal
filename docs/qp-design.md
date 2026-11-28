# Обробка подій CargoSeal

| Власник (пріоритет) | Ресурси | Сигнали |
|---|---|---|
| Container (3) | GPIO PIR і LED, I²C MPU6050, ADC, режими та тривога | SAMPLE, LIGHT, I2C_READY, RETRY_IO, COMMAND, COMMIT_OK, COMMIT_FAILED |
| Console (2) | TX, розбір RX, контроль втрат і статистика | SERVICE, RX_BYTE, TX_DONE, LINE |
| History (1) | Сторінки Flash 14 і 15, читання CRC, commit marker | RECORD, STORE_STEP, COMMAND |

У sensor ЛР4 одній задачі належали опитування й правила. Container бере обидві ролі. Усунено доступ інших задач до policy, зокрема читання полів при STATUS. Консоль передає COMMAND і отримує текст LINE. Копія RECORD містить послідовність, режим, значення та alarm на момент події. History надсилає адресну квитанцію після readback або відмови. Стан зберігається всередині власників, UART та I²C ISR надсилають FromISR-події. Доступ у критичній секції використано лише у вимірювальному коді знімка статистики. Драйвер HAL та переривання обмінюються поточним байтом RX і станом самого дескриптора UART.

Статичні стеки Container/Console/History становлять 1152/896/896 Б, черги — 18/32/12 місць. Див. [взаємодію](statecharts/owners.svg), [Container](statecharts/container.svg), [Console](statecharts/console.svg) і [History](statecharts/history.svg). Для UART первинний тригер RX запускає парсер; частина команд змінює локальний стан або надсилає запит до іншого AO. Для I²C ISR вимикає IRQ до обробки відповідного кроку, для Flash періодична подія перевіряє завершення.

Пік черги реєструють traceQUEUE_SEND і traceQUEUE_SEND_FROM_ISR після визначення наступного рівня, мінімальну кількість вільних блоків надає QF_getPoolMin. TASKS бере знімок uxTaskGetSystemState, STACK додає MSP і мінімальний залишок стека з task snapshot. QSTAT показує кумулятивні екстремуми від старту. Виміри реального виконання цих команд на MCU потребують повного образу.
