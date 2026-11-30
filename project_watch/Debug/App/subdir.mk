################################################################################
# Automatically-generated file. Do not edit!
# Toolchain: GNU Tools for STM32 (12.3.rel1)
################################################################################

# Add inputs and outputs from these tool invocations to the build variables 
C_SRCS += \
../App/app.c \
../App/buzzer.c \
../App/exti.c \
../App/i2c_bus.c \
../App/log.c \
../App/max30100.c \
../App/sensor_task.c \
../App/time_task.c \
../App/ui_task.c 

OBJS += \
./App/app.o \
./App/buzzer.o \
./App/exti.o \
./App/i2c_bus.o \
./App/log.o \
./App/max30100.o \
./App/sensor_task.o \
./App/time_task.o \
./App/ui_task.o 

C_DEPS += \
./App/app.d \
./App/buzzer.d \
./App/exti.d \
./App/i2c_bus.d \
./App/log.d \
./App/max30100.d \
./App/sensor_task.d \
./App/time_task.d \
./App/ui_task.d 


# Each subdirectory must supply rules for building sources it contributes
App/%.o App/%.su App/%.cyclo: ../App/%.c App/subdir.mk
	arm-none-eabi-gcc "$<" -mcpu=cortex-m4 -std=gnu11 -g3 -DDEBUG -DUSE_HAL_DRIVER -DSTM32F446xx -c -I../Core/Inc -I../Drivers/STM32F4xx_HAL_Driver/Inc -I../Drivers/STM32F4xx_HAL_Driver/Inc/Legacy -I../Middlewares/Third_Party/FreeRTOS/Source/include -I../Middlewares/Third_Party/FreeRTOS/Source/portable/GCC/ARM_CM4F -I../Drivers/CMSIS/Device/ST/STM32F4xx/Include -I../Drivers/CMSIS/Include -I"E:/UT/Emb/workspace/RTOS/project_watch/Core/Src/TraceRecorder_Stream/config" -I"E:/UT/Emb/workspace/RTOS/project_watch/Core/Src/TraceRecorder_Stream/include" -I"E:/UT/Emb/workspace/RTOS/project_watch/Core/Src/TraceRecorder_Stream/streamports/Jlink_RTT/config" -I"E:/UT/Emb/workspace/RTOS/project_watch/Core/Src/TraceRecorder_Stream/streamports/Jlink_RTT/include" -I"E:/UT/Emb/workspace/RTOS/project_watch/App" -I../Middlewares/Third_Party/FreeRTOS/Source/CMSIS_RTOS_V2 -I"E:/UT/Emb/workspace/RTOS/project_watch/Core" -I"E:/UT/Emb/workspace/RTOS/project_watch/Drivers/SSD1306" -I"E:/UT/Emb/workspace/RTOS/project_watch/Debug/App" -O0 -ffunction-sections -fdata-sections -Wall -fstack-usage -fcyclomatic-complexity -MMD -MP -MF"$(@:%.o=%.d)" -MT"$@" --specs=nano.specs -mfpu=fpv4-sp-d16 -mfloat-abi=hard -mthumb -o "$@"

clean: clean-App

clean-App:
	-$(RM) ./App/app.cyclo ./App/app.d ./App/app.o ./App/app.su ./App/buzzer.cyclo ./App/buzzer.d ./App/buzzer.o ./App/buzzer.su ./App/exti.cyclo ./App/exti.d ./App/exti.o ./App/exti.su ./App/i2c_bus.cyclo ./App/i2c_bus.d ./App/i2c_bus.o ./App/i2c_bus.su ./App/log.cyclo ./App/log.d ./App/log.o ./App/log.su ./App/max30100.cyclo ./App/max30100.d ./App/max30100.o ./App/max30100.su ./App/sensor_task.cyclo ./App/sensor_task.d ./App/sensor_task.o ./App/sensor_task.su ./App/time_task.cyclo ./App/time_task.d ./App/time_task.o ./App/time_task.su ./App/ui_task.cyclo ./App/ui_task.d ./App/ui_task.o ./App/ui_task.su

.PHONY: clean-App

