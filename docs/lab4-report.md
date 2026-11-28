# ЛР4 CargoSeal

Літвінов Руслан Олексійович, ІО-36. Nucleo-C031C6, STM32 HAL, FreeRTOS-Kernel V10.6.2/GCC ARM_CM0, Docker, Wokwi.

Оцінено перенесення власного продукту на дві робочі задачі: sensor priority3, stack768 B, IMU/PIR20 ms та ADCcalendar50 ms; io priority1, stack1536 B, UART/commands/storage з notification або10-ms очікуванням. Queue передає8копій events, mutex захищає policy та IMU. [Архітектура](rtos-design.md).

Повна статична конфігурація потребує29948 B коду за доступних28672 B і11376/12288 B RAM. ARM link не завершився; FR-01–18 на повному RTOS-продукті залишаються failed. Діагностичні образи не є його функціональною заміною. `make build` відтворює цей негативний результат, `make build-lab3` збирає збережену ЛР3, `make build-lab3-observed` — її окрему копію з UART counters. `make test` перевіряє переносимі модулі та bare-metal adapter, без твердження про RTOS races.

Повторні baseline S1/S3, адресні NACK,30SDA timeout/recovery, затриманий старт, UART40–200 Hz,4096-byte flood та окремі шість OS experiments збережені в [captures](captures/lab4/). [Порівняльна таблиця й шість гіпотез](comparison.md), [результати та hashes](metrics/lab4/). S3 має негативні FR-07 max122,852 ms та FR-14 max163,719 ms за цілі100 ms. Flash retention обмежена конкретним readback моделі; CRC/commit/power-cut перевірено на хості.

Первинний UART і native VCD не синтезовані. `.vcd.gz` є безвтратним пакуванням; `vcd-origin.json` містить SHA-256 розпакованого оригіналу. `stand-identity.json` — декларація перед запуском, фактичне виконання визначає `capture/result.json` або `S2.result.json`, а не її початкове поле executed. Ідентичності ELF та source baseline перевірені окремо.

Годинний baseline S2:3603845MCUms/719STATUS/30NEARBY,3IMU/PIRmissed;негативний результат збережено. [S2](captures/lab4/observed-S2/capture/S2.result.json), [PDF](lab4-report.pdf).
