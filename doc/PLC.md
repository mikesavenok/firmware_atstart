
1. Верхний уровень (main.c и freertos_app.c)

• В main.c создаются экземпляры:
	• S_IoBus stIoBus; — образ физических каналов ввода-вывода (аналог GVL со структурами модулей в CODESYS).
	• S_ModbusTable stModbusTable1; — таблица обмена Modbus TCP.
	• S_PrgPlc stPrgPlc;, S_PrgVentilation stPrgVentilation;, S_PrgModbus stPrgModbus; — три программы цикла (плюс stRetain из retain.c).
	
• Инициализация при старте (main.c):
	• PrgPlc_Init(&stPrgPlc, &stIoBus);
	• PrgVentilation_Init(&stPrgVentilation, &stPrgPlc); (если вентиляции нужны готовые датчики/флаги из PrgPlc)
	• PrgModbus_Init(&stPrgModbus, &stModbusTable1);
	
• Цикл задачи FreeRTOS (freertos_app.c):
	• По очереди вызываются три программы: PrgPlc(&stPrgPlc); → PrgVentilation(&stPrgVentilation); → PrgModbus(&stPrgModbus);.

2. Разделение ролей (как в CODESYS)

• PrgPlc: работает с stIoBus (клеммы/модули), обрабатывает датчики и хранит их готовые значения (градусы, бары) и общие флаги.

• PrgVentilation: управляет оборудованием (stDamperSupply, stFanSupply), берёт уставки из stRetain, а сигналы датчиков — из stPrgPlc (через const S_PrgPlc *, только на чтение).

• PrgModbus: обменивается со SCADA/панелью, напрямую читая и записывая переменные в stRetain, stPrgPlc и stPrgVentilation (пути в prg_modbus.h станут короткими, без stApp.).
