#define main baseline_regression_main
#include "test_runtime.c"
#undef main
void HAL_UART_ErrorCallback(UART_HandleTypeDef *);
int main(void)
{
    assert(baseline_regression_main()==0);
    /* No foreground service while callbacks fill the actual 511-byte RX ring. */
    char burst[641];memset(burst,'X',640);burst[640]=0;
    inject(burst);inject("\n");run(100);inject("\n");run(100);
    huart2.ErrorCode=HAL_UART_ERROR_ORE;HAL_UART_ErrorCallback(&huart2);
    huart2.ErrorCode=HAL_UART_ERROR_FE;HAL_UART_ErrorCallback(&huart2);
    huart2.ErrorCode=0;
    unsigned prior=count("STATUS mode=");
    inject("STATUS\nSTATS\n");run(2500);
    assert(count("STATUS mode=")==prior+1);
    assert(strstr(output,"UART_ERRORS ring=130 ore=1 other=1"));
    assert(strstr(output,"rx_dropped=132"));
    puts("PASS: observed baseline actual RX ring drops130, injected HAL ORE1/FE1, receive rearm and STATUS recovery; host callback model, not wire ORE");
    return 0;
}
