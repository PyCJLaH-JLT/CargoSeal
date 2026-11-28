#include "app.h"
#include "rtos_support.h"
#include <string.h>
static const char *const names[] = {"loop",    "loop_period", "imu_pir",     "adc",
                                    "command", "flash",       "lf_dispatch", "tx_service"};
static cs_perf_stat live[8], snapshot[8];
static uint32_t started[8], expected[8], previous, past, work, load, peak;
unsigned tx_peak_bytes;
static unsigned row = 8, high[3];
void observe_queue(void *q, unsigned used) {
    QActive *const owners[] = {historyAO, consoleAO, sensorAO};
    for (unsigned i = 0; i < 3; ++i)
        if (owners[i] && q == owners[i]->eQueue && high[i] < used)
            high[i] = used;
}
void measure_begin(unsigned i, uint32_t period) {
    uint32_t now = cs_perf_now();
    started[i] = now;
    if (i == 0 && live[i].count)
        cs_perf_add(&live[1], now - previous);
    if (i == 0)
        previous = now;
    if (period) {
        if (!live[i].count)
            expected[i] = now;
        uint32_t due = (int32_t)(now - expected[i]) < 0 ? now : expected[i];
        cs_perf_release(&live[i], now, due, period);
        expected[i] = expected[i] + period;
    }
}
void measure_end(unsigned i) {
    uint32_t now = cs_perf_now(), duration = now - started[i];
    cs_perf_add(&live[i], duration);
    if (i == 0 || i == 2 || i == 3 || i == 5)
        work += duration;
    if (now - past >= 1000000U) {
        load = (uint32_t)((uint64_t)work * 1000 / (now - past));
        if (load > peak)
            peak = load;
        past = now;
        work = 0;
    }
}
void receive_latency(uint32_t at) {
    uint32_t latency = cs_perf_now() - at * 1000U;
    cs_perf_add(&live[6], latency);
    if (latency > 100000)
        ++live[6].over_deadline;
}
void diagnostics_command(cs_command cmd) {
    if (cmd == CS_CMD_QSTAT) {
        reply("QUEUE History max_used=%u/12 Console max_used=%u/32 Container max_used=%u/18\r\n",
              high[0], high[1], high[2]);
        reply("POOL 1 min_free=%u/32 POOL 2 min_free=%u/12 POOL 3 min_free=%u/5\r\n",
              QF_getPoolMin(1), QF_getPoolMin(2), QF_getPoolMin(3));
        return;
    }
    if (cmd == CS_CMD_STATS) {
        if (row < 8) {
            reply("ERR STATS BUSY\r\n");
            return;
        }
        taskENTER_CRITICAL();
        memcpy(snapshot, live, sizeof live);
        taskEXIT_CRITICAL();
        row = 0;
        reply("METRICS build=%s t_us=%lu timer=SysTick clock_resolution_us=1000 load_permille=%lu "
              "load_max_permille=%lu\r\n",
              CS_BUILD_ID, (unsigned long)cs_perf_now(), (unsigned long)load, (unsigned long)peak);
    }
    if (cmd != CS_CMD_TASKS)
        reply("MEMORY stack_used=%u stack_reserved=1536 heap_peak=%u tx_peak=%u rx_peak=%u "
              "tx_dropped=%lu rx_dropped=%lu\r\n",
              cs_stack_used(), cs_heap_peak(), tx_peak_bytes, high[1], (unsigned long)tx_losses,
              (unsigned long)rx_losses);
    cs_rtos_report(tx_losses + rx_losses);
}
void diagnostics_step(void) {
    if (cs_rtos_report_step() || row >= 8)
        return;
    cs_perf_stat *s = &snapshot[row];
    const char *name = names[row++];
    reply("STAT name=%s n=%lu min_us=%lu avg_us=%lu max_us=%lu late_us=%lu missed=%lu deadline=%lu "
          "jitter_min_us=%ld jitter_max_us=%ld\r\n",
          name, (unsigned long)s->count, (unsigned long)s->min,
          (unsigned long)(s->count ? s->sum / s->count : 0), (unsigned long)s->max,
          (unsigned long)s->late_max, (unsigned long)s->missed, (unsigned long)s->over_deadline,
          (long)s->jitter_min, (long)s->jitter_max);
    reply("HIST name=%s abs_jitter_bins_us=100,1000,5000,20000,inf counts=%lu,%lu,%lu,%lu,%lu\r\n",
          name, (unsigned long)s->histogram[0], (unsigned long)s->histogram[1],
          (unsigned long)s->histogram[2], (unsigned long)s->histogram[3],
          (unsigned long)s->histogram[4]);
}
