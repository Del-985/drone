drone-fw/
├── README.md
├── docs/
│   └── ...           # unchanged
├── tools/
│   └── ...           # unchanged
├── configs/
│   └── ...           # unchanged
├── common/
│   ├── include/
│   │   ├── ipc.h
│   │   ├── mailbox.h
│   │   └── utils.h
│   └── src/
│       └── utils.c
├── a7/
│   ├── bootloader/
│   │   ├── src/
│   │   │   ├── main.c
│   │   │   ├── memory.c
│   │   │   └── idt.c
│   │   └── include/
│   │       └── bootloader.h
│   ├── kernel/
│   │   ├── src/
│   │   │   ├── scheduler.c
│   │   │   ├── syscalls.c
│   │   │   ├── ipc_a7.c
│   │   │   └── interrupts.c
│   │   └── include/
│   │       └── kernel.h
│   ├── drivers/
│   │   ├── uart.c
│   │   ├── spi.c
│   │   ├── i2c.c
│   │   └── gpio.c
│   ├── apps/
│   │   ├── mission_logic.c
│   │   └── telemetry.c
│   ├── linker/
│   │   └── a7.ld
│   └── Makefile
├── m4/
│   ├── bootloader/
│   │   ├── main.c
│   │   └── vectors.s   # Only boot vectors in ASM, everything else in C
│   ├── kernel/
│   │   ├── rtos.c
│   │   ├── scheduler.c
│   │   └── context_switch.s # (minimal ASM)
│   ├── drivers/
│   │   ├── pwm.c
│   │   ├── adc.c
│   │   ├── imu_i2c.c
│   │   └── gpio.c
│   ├── flight_control/
│   │   ├── stabilization.c
│   │   ├── sensor_fusion.c
│   │   └── actuators.c
│   ├── linker/
│   │   └── m4.ld
│   └── Makefile
├── integration/
│   ├── ipc/
│   │   ├── mailbox.c
│   │   └── shared_mem.c
│   ├── tests/
│   │   ├── ipc_test.c
│   │   └── flight_stack_test.c
│   └── ground_station/
│       ├── mavlink_parser.c
│       └── comms.c
├── third_party/
│   ├── FreeRTOS/         # If you use an RTOS as a fallback, keep it here, all user code is still C
│   ├── CMSIS/            # Cortex Microcontroller Software Interface Standard (vendor startup)
│   └── vendor_drivers/   # Only if using reference C drivers
├── .gitignore
└── CMakeLists.txt (or top-level Makefile)
