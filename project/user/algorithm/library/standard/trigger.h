#ifndef USER_ALGORITHM_LIBRARY_STANDARD_TRIGGER_H_
#define USER_ALGORITHM_LIBRARY_STANDARD_TRIGGER_H_

#include <stdbool.h>

/* Бистабильный триггер с приоритетом сброса (аналог RS из CODESYS) */
typedef struct {
    bool SET;    /* Вход установки выхода Q1 в true */
    bool RESET1; /* Доминирующий вход сброса выхода Q1 в false */
    bool Q1;     /* Выход триггера */
} S_Rs;

/* Выполнить шаг триггера RS (при одновременных SET и RESET1 выход Q1 = false) */
void fbRs(S_Rs *stRs);

#endif /* USER_ALGORITHM_LIBRARY_STANDARD_TRIGGER_H_ */