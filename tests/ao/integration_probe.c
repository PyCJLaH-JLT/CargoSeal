/* Link-only port check. No sensor acquisition or custody log runs in this target. */
#include "app.h"
#include "rtos_support.h"
static QActive active[3];
static QTimeEvt timer[3];
static QEvtPtr queues[3][4];
static StackType_t stacks[3][128];
static QF_MPOOL_EL(Input) pool[8];
static const char *const labels[]={"History","Console","Container"};
static QState ready(QActive *me,QEvt const *e){
    if(e->sig==SERVICE)return Q_HANDLED();
    return Q_SUPER(&QHsm_top);
}
static QState boot(QActive *me,QEvt const *e){(void)e;return Q_TRAN(&ready);}
void vApplicationTickHook(void){BaseType_t w=pdFALSE;QF_TICK_FROM_ISR(&w,NULL);portYIELD_FROM_ISR(w);}
void observe_queue(void *q,unsigned n){(void)q;(void)n;}
void cs_rtos_line(const char *s){(void)s;}
void cs_runtime_poll(void){}
void QF_onStartup(void){}
void QF_onCleanup(void){}
Q_NORETURN Q_onError(char const *const module,int_t const id){(void)id;cs_rtos_fatal(module);for(;;){}}
void cs_rtos_start(void){
    QF_init();QF_poolInit(pool,sizeof pool,sizeof(Input));
    for(unsigned i=0;i<3;++i){
        QActive_ctor(&active[i],Q_STATE_CAST(&boot));
        QTimeEvt_ctorX(&timer[i],&active[i],SERVICE,0);
        QActive_setAttr(&active[i],TASK_NAME_ATTR,labels[i]);
        QActive_start(&active[i],i+1,queues[i],4,stacks[i],sizeof stacks[i],NULL);
        QTimeEvt_armX(&timer[i],1,20);
    }
    QF_run();
}
