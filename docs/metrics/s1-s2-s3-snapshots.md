# S1–S3: накопичені snapshots на виміряному ELF

ELF SHA-256 `4ed0f50d97b74b8b4ba2bb74a5432d72f866ca0757d987942e3dc1519fe7cb99`, SysTick 1 ms. Значення `0` у min/max означає нерозрізнену коротку тривалість, а `n=0` — відсутність виміру; середні обчислені з квантизованих значень. Статистики з початку запуску до METRICS, межі не збігаються з інтервалом STATUS. S1 включає попередній fault.

## S1

STATUS: 26 рядків від 58178 до 178668 ms; snapshot: `METRICS build=90392f53-2e36b428364c t_us=180698000 timer=SysTick clock_resolution_us=1000 load_permille=147 load_max_permille=198`

`MEMORY stack_used=1164 stack_reserved=2048 heap_peak=0 tx_peak=1594 rx_peak=20 tx_dropped=0 rx_dropped=0`

| Задача | n | min/avg/max, µs | jitter min/max, µs | missed | deadline |
|---|---:|---:|---:|---:|---:|
| loop | 1289854 | 0/131/28000 | — | — | — |
| loop_period | 1289854 | 0/140/28000 | — | — | — |
| imu_pir | 9031 | 0/1892/10000 | -2000/21000 | 1 | 0 |
| adc | 3613 | 0/47/1000 | -4000/3000 | 0 | 0 |
| command | 37 | 0/2891/16000 | — | — | — |
| flash | 0 | — | — | — | — |
| lf_dispatch | 38 | 0/1078/20000 | — | — | 0 |
| tx_service | 297 | 0/107/1000 | — | — | — |

## S2

STATUS: 723 рядків від 10531 до 3615155 ms; snapshot: `METRICS build=90392f53-2e36b428364c t_us=3617189000 timer=SysTick clock_resolution_us=1000 load_permille=148 load_max_permille=220`

`MEMORY stack_used=1168 stack_reserved=2048 heap_peak=0 tx_peak=1633 rx_peak=20 tx_dropped=0 rx_dropped=0`

| Задача | n | min/avg/max, µs | jitter min/max, µs | missed | deadline |
|---|---:|---:|---:|---:|---:|
| loop | 24354906 | 0/140/28000 | — | — | — |
| loop_period | 24354906 | 0/148/28000 | — | — | — |
| imu_pir | 180856 | 2000/2026/5000 | -13000/22000 | 1 | 0 |
| adc | 72342 | 0/141/1000 | -18000/18000 | 0 | 0 |
| command | 735 | 2000/2657/17000 | — | — | — |
| flash | 0 | — | — | — | — |
| lf_dispatch | 736 | 0/514/20000 | — | — | 0 |
| tx_service | 5215 | 0/89/1000 | — | — | — |

## S3

STATUS: 2406 рядків від 16160 до 136240 ms; snapshot: `METRICS build=90392f53-2e36b428364c t_us=138296000 timer=SysTick clock_resolution_us=1000 load_permille=167 load_max_permille=270`

`MEMORY stack_used=1240 stack_reserved=2048 heap_peak=0 tx_peak=1627 rx_peak=21 tx_dropped=0 rx_dropped=0`

| Задача | n | min/avg/max, µs | jitter min/max, µs | missed | deadline |
|---|---:|---:|---:|---:|---:|
| loop | 859157 | 0/152/27000 | — | — | — |
| loop_period | 859157 | 0/160/27000 | — | — | — |
| imu_pir | 6911 | 2000/2483/6000 | -6000/24000 | 1 | 0 |
| adc | 2765 | 0/28/1000 | -27000/27000 | 0 | 0 |
| command | 2408 | 2000/2512/16000 | — | — | — |
| flash | 0 | — | — | — | — |
| lf_dispatch | 2409 | 0/499/20000 | — | — | 0 |
| tx_service | 5672 | 0/306/1000 | — | — | — |

LOAD — оцінка зазначених ділянок foreground, не повна зайнятість ядра. Heap peak показує лише виміряну arena. S2 обраний STATUS-інтервал 3 604 624 ms без регресій. S3: 437 спостережень, максимум 141.120 ms проти цілі 100 ms.

Окремий інструментований diagnostic ELF `cabf8db842e5aa1d344025b49a6984221ca9291c6e22c07b9dc77353146c427e`, не S1/S2/S3: одноразове ERASE сторінок 14–15: HAL unlock=0, erase=0 (HAL_OK), PageError=0xffffffff, SR/CR/error=0; readback 4096 non-FF, app ok=0, STORAGE_FAULT. GDB дампи по 4096 нульових bytes до та після однакові. Етап — перевірка readback після HAL_OK; причина взаємодії HAL/моделі невідома. CRC write/retention не підтверджено.
