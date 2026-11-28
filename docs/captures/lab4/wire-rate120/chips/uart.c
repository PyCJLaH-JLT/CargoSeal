#include "wokwi-api.h"
static uart_dev_t port;
static timer_t sequencer,periodic;
static pin_t error,mark;
static unsigned phase;
static uint32_t rate;
static uint8_t status[]="STATUS\n";
static uint8_t stats[]="STATS\nLOG STATUS\n";
static void write(uint8_t *bytes,uint32_t count)
{ if(!uart_write(port,bytes,count))pin_write(error,HIGH); }
static void request(void *unused)
{
    (void)unused;
    write(status,sizeof status-1);pin_write(mark,!pin_read(mark));
}
static void sequence(void *unused)
{
    (void)unused;
    if(phase==0){write(stats,sizeof stats-1);phase=1;timer_start(sequencer,1000000,false);}
    else if(phase==1){timer_start(periodic,1000000U/rate,true);phase=2;timer_start(sequencer,32000000,false);}
    else if(phase==2){timer_stop(periodic);phase=3;timer_start(sequencer,500000,false);}
    else {
        write(stats,sizeof stats-1);
        timer_start(periodic,1000000,true);
    }
}
void chip_init(void)
{
    error=pin_init("ERROR",OUTPUT_LOW);mark=pin_init("MARK",OUTPUT_LOW);
    rate=attr_read(attr_init("rate",40));
    if(!rate || rate>1000){pin_write(error,HIGH);return;}
    const uart_config_t config={.tx=pin_init("TX",INPUT_PULLUP),
        .rx=pin_init("UNUSED_RX",INPUT),.baud_rate=115200};
    port=uart_init(&config);
    timer_config_t q={.callback=request,.user_data=0};periodic=timer_init(&q);
    timer_config_t s={.callback=sequence,.user_data=0};sequencer=timer_init(&s);
    timer_start(sequencer,1000000,false);
}
