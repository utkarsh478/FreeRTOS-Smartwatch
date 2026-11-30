################################################################################
# Automatically-generated file. Do not edit!
# Toolchain: GNU Tools for STM32 (12.3.rel1)
################################################################################

# Add inputs and outputs from these tool invocations to the build variables 
C_SRCS += \
../Core/Src/TraceRecorder_Stream/streamports/Jlink_RTT/SEGGER_RTT.c \
../Core/Src/TraceRecorder_Stream/streamports/Jlink_RTT/trcStreamPort.c 

OBJS += \
./Core/Src/TraceRecorder_Stream/streamports/Jlink_RTT/SEGGER_RTT.o \
./Core/Src/TraceRecorder_Stream/streamports/Jlink_RTT/trcStreamPort.o 

C_DEPS += \
./Core/Src/TraceRecorder_Stream/streamports/Jlink_RTT/SEGGER_RTT.d \
./Core/Src/TraceRecorder_Stream/streamports/Jlink_RTT/trcStreamPort.d 


# Each subdirectory must supply rules for building sources it contributes
Core/Src/TraceRecorder_Stream/streamports/Jlink_RTT/%.o Core/Src/TraceRecorder_Stream/streamports/Jlink_RTT/%.su Core/Src/TraceRecorder_Stream/streamports/Jlink_RTT/%.cyclo: ../Core/Src/TraceRecorder_Stream/streamports/Jlink_RTT/%.c Core/Src/TraceRecorder_Stream/streamports/Jlink_RTT/subdir.mk
	arm-none-eabi-gcc "$<" -mcpu=cortex-m4 -std=gnu11 -g3 -DDEBUG -DUSE_HAL_DRIVER -DSTM32F446xx -c -I../Core/Inc -I../Drivers/STM32F4xx_HAL_Driver/Inc -I../Drivers/STM32F4xx_HAL_Driver/Inc/Legacy -I../Middlewares/Third_Party/FreeRTOS/Source/include -I../Middlewares/Third_Party/FreeRTOS/Source/portable/GCC/ARM_CM4F -I../Drivers/CMSIS/Device/ST/STM32F4xx/Include -I../Drivers/CMSIS/Include -I"E:/UT/Emb/workspace/RTOS/project_watch/Core/Src/TraceRecorder_Stream/config" -I"E:/UT/Emb/workspace/RTOS/project_watch/Core/Src/TraceRecorder_Stream/include" -I"E:/UT/Emb/workspace/RTOS/project_watch/Core/Src/TraceRecorder_Stream/streamports/Jlink_RTT/config" -I"E:/UT/Emb/workspace/RTOS/project_watch/Core/Src/TraceRecorder_Stream/streamports/Jlink_RTT/include" -I"E:/UT/Emb/workspace/RTOS/project_watch/App" -I../Middlewares/Third_Party/FreeRTOS/Source/CMSIS_RTOS_V2 -I"E:/UT/Emb/workspace/RTOS/project_watch/Core" -I"E:/UT/Emb/workspace/RTOS/project_watch/Drivers/SSD1306" -I"E:/UT/Emb/workspace/RTOS/project_watch/Debug/App" -O0 -ffunction-sections -fdata-sections -Wall -fstack-usage -fcyclomatic-complexity -MMD -MP -MF"$(@:%.o=%.d)" -MT"$@" --specs=nano.specs -mfpu=fpv4-sp-d16 -mfloat-abi=hard -mthumb -o "$@"

clean: clean-Core-2f-Src-2f-TraceRecorder_Stream-2f-streamports-2f-Jlink_RTT

clean-Core-2f-Src-2f-TraceRecorder_Stream-2f-streamports-2f-Jlink_RTT:
	-$(RM) ./Core/Src/TraceRecorder_Stream/streamports/Jlink_RTT/SEGGER_RTT.cyclo ./Core/Src/TraceRecorder_Stream/streamports/Jlink_RTT/SEGGER_RTT.d ./Core/Src/TraceRecorder_Stream/streamports/Jlink_RTT/SEGGER_RTT.o ./Core/Src/TraceRecorder_Stream/streamports/Jlink_RTT/SEGGER_RTT.su ./Core/Src/TraceRecorder_Stream/streamports/Jlink_RTT/trcStreamPort.cyclo ./Core/Src/TraceRecorder_Stream/streamports/Jlink_RTT/trcStreamPort.d ./Core/Src/TraceRecorder_Stream/streamports/Jlink_RTT/trcStreamPort.o ./Core/Src/TraceRecorder_Stream/streamports/Jlink_RTT/trcStreamPort.su

.PHONY: clean-Core-2f-Src-2f-TraceRecorder_Stream-2f-streamports-2f-Jlink_RTT

