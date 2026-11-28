#include "wokwi-api.h"
static pin_t force,marker;
static timer_t timer;
static unsigned low,cycles;
static void change(void *unused)
{
    (void)unused;
    if(!low){
        pin_mode(force,OUTPUT_LOW);pin_write(marker,HIGH);low=1;
        timer_start(timer,2000000,false);
    }else{
        pin_mode(force,INPUT);pin_write(marker,LOW);low=0;
        if(++cycles<30)timer_start(timer,2000000,false);
    }
}
void chip_init(void)
{
    force=pin_init("SDA_FORCE",INPUT);
    marker=pin_init("MARK",OUTPUT_LOW);
    timer_config_t config={.callback=change,.user_data=0};
    timer=timer_init(&config);timer_start(timer,10000000,false);
}
