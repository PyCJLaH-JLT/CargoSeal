#include "telemetry.h"
static unsigned accepted;
void cs_telemetry_accept(const cs_event *event) {(void)event;++accepted;}
unsigned cs_telemetry_count(void) {return accepted;}
