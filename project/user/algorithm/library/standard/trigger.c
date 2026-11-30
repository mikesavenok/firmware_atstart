#include "algorithm/library/standard/trigger.h"
#include <stddef.h> /* Для макроса NULL (проверка пустого указателя) */

/* Бистабильный триггер с приоритетом сброса (аналог RS из CODESYS) */
void fbRs(S_Rs *stRs)
{
    if (stRs == NULL) /* Защита от передачи пустого указателя */
    {
        return;
    }

    /* Сначала проверяем RESET1, так как у RS-триггера сброс доминирует над установкой */
    if (stRs->RESET1 == true)
    {
        stRs->Q1 = false;
    }
    else if (stRs->SET == true)
    {
        stRs->Q1 = true;
    }
    /* Если оба входа false — выход Q1 сохраняет своё предыдущее состояние */
}