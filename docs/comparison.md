# CargoSeal: super loop і FreeRTOS

Вимірювання 17.11.2026: Ubuntu 24.04, Docker, STM32 HAL, Wokwi 4.1.0, Nucleo-C031C6, 48 MHz, USART2 115200 8N1. Попередня Lab3 збережена окремо. Для повторного вимірювання скопійовано її джерела й додано лише UART ring/ORE/other counters та build ID: `lab3obs-3e652ab71d50`, ELF SHA-256 `803c92becfcf55a76a015782ff615a5da6a671e04880e6b6dd87d15cf77f4d88`. Повний RTOS-кандидат не створив ELF через перевищення Flash на 1276 B. Немає підстав підставляти діагностичні образи замість цього продукту.

| Метрика | Super loop | Повний FreeRTOS | Різниця / висновок |
|---|---:|---:|---|
| Flash, B | 27512 | 29948 | +2436 (+8,85%); RTOS перевищує 28672 B |
| RAM із резервами, B | 9712 | 11376 | +1664 (+17,13%); runtime HWM продукту невідомий |
| PIR–кінець EVENT max, S3 | 122,852 ms, 439 пар | немає образу | FR-07 бази не виконує 100 ms |
| LF–кінець STATUS max, S3 | 163,719 ms, 1652 пари | немає образу | FR-14 бази не виконує 100 ms |
| Jitter IMU/ADC max, S3 VCD | 18,938 / 31,902 ms | немає образу | Перевагу ОС не встановлено |
| Пропуски IMU/ADC, 150020 MCUms S3 | 0 / 0 | немає образу | Парного виміру немає |
| UART 80 Hz за 32 s | TX dropped=624, RX=0 | немає образу | Насичення TX; без парного порівняння |
| ERASE | 13 ms, ok=0 | немає образу | Успішний flash blackout не виміряно |
| Foreground load S3 | 24,1%, max window 30,0% | немає образу | Це не breakdown task/ISR/idle |
| MSP S3 used/reserved | 1248/2048 B | reserve1536; used невідомий | Два runtime-значення не отримано |
| Перший periodic IMU GPIO end | 69,222 ms від reset0 | немає образу | Межа periodic task, не перший SELFTEST |
| Прикладні physical/nonblank lines | 806/796 | 981/966 | +175 physical, +21,71%; vendor/bench виключено |
| Новий observer | 1 adapter-файл, +2 рядки | 1 adapter-файл, +2 рядки | Sensor/control змін 0/0; виграш не показано |

S2 бази 17.11 тривав 3 603 845 безперервних MCUms: 719 STATUS, один BOOT, без FATAL, 30 NEARBY. IMU/PIR мав 180205 releases із трьома missed, ADC — 72083 без missed. Foreground load становив 14,9%, максимум вікна — 22,3%; MSP — 1168/2048 B, heap peak — 0, TX/RX drops — 0. Журнал має committed=0, dropped=30 і full: retention не підтверджено. VCD-префікс 154,107 s не замінює цілий UART. Повного RTOS S2 немає через link failure. [S2 result](captures/lab4/observed-S2/capture/S2.result.json), [незалежна перевірка](captures/lab4/observed-S2/capture/independent-validation.json).

RAM RTOS за map: data 128 + bss 9712 + MSP 1536 = 11376 B. ARM sizeof підтвердив TCB 92 B, StaticQueue 80 B і delivery 28 B. Статично виділено 2688 B стеків задач, три TCB, два queue/mutex control та вісім delivery; решта bss — 6364 B. LTO злив kernel/HAL/application, тому окремого достовірного внеску tasks/queue/list/port у Flash не отримано. [Докази](metrics/lab4/memory-attribution/result.json).

Дані: [метрики](metrics/lab4/), [власні captures](captures/lab4/). VCD має обмежений префікс; інтервал UART перевіряється окремо. FIFO command latency застосовується лише за відсутності втрат. S3 максимум включає стартовий backlog. Історичний S3 30.10 з max141,120 ms зберігає свою дату.

У контрольованій UART-серії STATUS подано модельним часом 32 s: при40/50 Hz TX drops=0/0, при60/80/120/200 —31/624/1986/4700, RX drops=0. Реальні періоди підтверджено UART_RX, фінальні counters — після зупинки input. 4096X+LF flood і60MODE/BAD/ACK підтвердили відновлення парсера;MODEmax23,941ms із60пар; target ORE залишився0. Host callback окремо перевірив ін’єктовані ORE1/FE1 та rearm.

Окремі kernel experiments: по30 mutex/binary waits20–21/50–51 ms;32task-notify і32ISR-notify; starvation100 ms з lower=0 та idle delta=0; queue64 спроб,4прийнято/60відхилено; heap128 B викликав malloc-failed hook; stack256 B викликав overflow hook при checking2, а checking0 дозволив вихід у guard. Адекватний стек1536 B залишив912 B до друку. Tick handler idle-window5–10s:1,652% при1000 Hz і0,709% при100 Hz. Цей останній дослід не виконав продуктове S3 на двох частотах.

## Гіпотези ЛР3

1. Flash: спростовано для оціненої конфігурації. Від початкових27388 B приріст2560 B перевищує ціль1284 B на1276 B.
2. UART: baseline80 Hz втрачає624 TX відповіді; точка втрат і пріоритет EVENT повного RTOS не підтверджені.
3. Витіснення: парний storage/S3 результат недоступний, успішний internal flash blackout моделі не встановлено.
4. Історія:102records та41byte-cut/full/reopen host перевірені; target retention і RTOS scheduling не підтверджені.
5. RAM: статичні11376/12288 B вкладаються; HWM усіх задач повного продукту не отримано.
6. Модульність: обидва observer-додавання потребували1adapter-файл+2рядки,0sensor/control змін; меншу кількість змін не показано. Baseline host-regression побачила9подій, RTOS runtime недоступний.

Виконуваною основою лишається super loop із виміряними негативними deadline-результатами. Висновок про Flash стосується оціненої конфігурації, а не всіх можливих RTOS-реалізацій на C031.
