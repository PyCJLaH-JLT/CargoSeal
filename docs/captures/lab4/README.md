# Власні дані CargoSeal, 17.11.2026

20 валідних запусків: baseline S1/S3, NACK/recovery, delayed startup, 30 SDA timeout/recovery, rehearsal, шість контрольованих UART rates, flood, шість окремих kernel executable variants та baseline S2. Kernel variants — bench1000/100, stack-on/off/adequate та heap; вони не є повним RTOS-продуктом. Оцінена повна конфігурація не створила ELF через перевищення Flash на 1276 B.

У кожному stand збережено незмінний ELF/HEX/map, diagram, декларацію ідентичності до запуску, raw UART, сценарій команд, результат колектора й native VCD у gzip. `vcd-origin.json` дає SHA-256 розпакованого VCD; `docs/metrics/lab4/capture-manifest.json` — хеші пакета. Вхідні custom chips містять власний код і стандартний Wokwi API header з позначеним джерелом.

`observed-S2` містить 3 603 845 безперервних MCUms, 719 STATUS, 30 NEARBY і три пропуски IMU/PIR; ADC missed=0. VCD охоплює лише префікс 154,107 s, цілий UART встановлює годинний інтервал. У `observed-S3` max PIR–EVENT 122,852 ms та LF–STATUS 163,719 ms порушують 100-ms вимоги. У всіх цих baseline stands ELF SHA-256 — 803c92becfcf55a76a015782ff615a5da6a671e04880e6b6dd87d15cf77f4d88.

Для незалежної перевірки з кореня репозиторію:

```sh
python3 tools/lab4_validate.py docs/captures/lab4/observed-S2/capture/uart.raw --build lab3obs-3e652ab71d50 --minimum 3600000
python3 tools/read_capture.py docs/captures/lab4/observed-S3/native.vcd.gz --output /tmp/cargoseal-s3-decoded.json
```

`tools/lab4_collect.py` — фактична версія колектора з rehearsal/S2; потрібен PySerial. Він створює новий `capture` і не перезаписує наявні вимірювання. Параметр stand указує окрему робочу копію стенда. RFC2217 — 127.0.0.1:48507, 115200 8N1. Повторний запуск має власний каталог результатів.
