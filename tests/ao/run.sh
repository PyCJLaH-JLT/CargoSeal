#!/bin/sh
set -eu
firmware=../../firmware
qp=$firmware/Middlewares/qpc
cc -ffunction-sections -fdata-sections -Wl,--gc-sections -std=gnu11 -O1 -g -Werror=implicit-function-declaration -I. -I"$firmware/App" -I"$firmware/Board" -I"$qp/ports/freertos" -I"$qp/include" -DCS_HOST_TEST '-DCS_BUILD_ID="host-qp"' \
 test_app.c "$firmware"/App/*.c "$qp"/ports/freertos/qf_port.c \
 "$qp"/src/qf/qep_hsm.c "$qp"/src/qf/qf_act.c "$qp"/src/qf/qf_dyn.c "$qp"/src/qf/qf_mem.c "$qp"/src/qf/qf_qact.c "$qp"/src/qf/qf_time.c \
 "$firmware"/Policy/*.c "$firmware"/Sensors/*.c "$firmware"/Board/integer_format.c "$firmware"/Board/diagnostics.c -lm -o /tmp/cargoseal-host
/tmp/cargoseal-host
for variant in motion full cut reboot queue-margin pool-margin; do /tmp/cargoseal-host "$variant"; done
for variant in queue-strict pool-strict; do
  code=0
  /tmp/cargoseal-host "$variant" || code=$?
  test "$code" = 77
done
