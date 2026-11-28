#include "wokwi-api.h"
static uart_dev_t port;
static timer_t timer;
static pin_t error,marker;
static unsigned phase,rounds;
static uint8_t burst[4097];
static uint8_t stats[]="STATS\nLOG STATUS\n";
static uint8_t transport[]="MODE TRANSPORT\nBAD\nSTATUS\nACK\n";
static uint8_t installed[]="MODE INSTALLED\nBAD\nSTATUS\nACK\n";
static uint8_t status[]="STATUS\n";
static void write(uint8_t *bytes,uint32_t count)
{ if(!uart_write(port,bytes,count))pin_write(error,HIGH); }
static void step(void *unused)
{
    (void)unused;
    if(phase==0){write(stats,sizeof stats-1);phase=1;timer_start(timer,1000000,false);}
    else if(phase==1){pin_write(marker,HIGH);write(burst,sizeof burst);phase=2;timer_start(timer,1000000,false);}
    else if(phase==2){pin_write(marker,LOW);write(stats,sizeof stats-1);phase=3;timer_start(timer,2000000,false);}
    else if(phase==3 && rounds<60){
        if(rounds&1)write(installed,sizeof installed-1);
        else write(transport,sizeof transport-1);
        ++rounds;timer_start(timer,500000,false);
    }else if(phase==3){write(stats,sizeof stats-1);phase=4;timer_start(timer,1000000,false);}
    else {write(status,sizeof status-1);timer_start(timer,1000000,false);}
}
void chip_init(void)
{
    for(unsigned i=0;i<4096;++i)burst[i]='X';burst[4096]='\n';
    error=pin_init("ERROR",OUTPUT_LOW);marker=pin_init("MARK",OUTPUT_LOW);
    const uart_config_t config={.tx=pin_init("TX",INPUT_PULLUP),
        .rx=pin_init("UNUSED_RX",INPUT),.baud_rate=115200};
    port=uart_init(&config);
    timer_config_t config_timer={.callback=step,.user_data=0};timer=timer_init(&config_timer);
    timer_start(timer,1000000,false);
}
