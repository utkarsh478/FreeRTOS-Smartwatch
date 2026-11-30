################################################################################
# Automatically-generated file. Do not edit!
# Toolchain: GNU Tools for STM32 (12.3.rel1)
################################################################################

# Add inputs and outputs from these tool invocations to the build variables 
C_SRCS += \
../Drivers/SSD1306/ssd1306.c \
../Drivers/SSD1306/ssd1306_fonts.c 

OBJS += \
./Drivers/SSD1306/ssd1306.o \
./Drivers/SSD1306/ssd1306_fonts.o 

C_DEPS += \
./Drivers/SSD1306/ssd1306.d \
./Drivers/SSD1306/ssd1306_fonts.d 


# Each subdirectory must supply rules for building sources it contributes
Drivers/SSD1306/%.o Drivers/SSD1306/%.su Drivers/SSD1306/%.cyclo: ../Drivers/SSD1306/%.c Drivers/SSD1306/subdir.mk
	arm-none-eabi-gcc "$<" -mcpu=cortex-m4 -std=gnu11 -g3 -DDEBUG -DUSE_HAL_DRIVER -DSTM32F446xx -c -I../Core/Inc -I../Drivers/STM32F4xx_HAL_Driver/Inc -I../Drivers/STM32F4xx_HAL_Driver/Inc/Legacy -I../Middlewares/Third_Party/FreeRTOS/Source/include -I../Middlewares/Third_Party/FreeRTOS/Source/portable/GCC/ARM_CM4F -I../Drivers/CMSIS/Device/ST/STM32F4xx/Include -I../Drivers/CMSIS/Include -I"E:/UT/Emb/workspace/RTOS/project_watch/Core/Src/TraceRecorder_Stream/config" -I"E:/UT/Emb/workspace/RTOS/project_watch/Core/Src/TraceRecorder_Stream/include" -I"E:/UT/Emb/workspace/RTOS/project_watch/Core/Src/TraceRecorder_Stream/streamports/Jlink_RTT/config" -I"E:/UT/Emb/workspace/RTOS/project_watch/Core/Src/TraceRecorder_Stream/streamports/Jlink_RTT/include" -I"E:/UT/Emb/workspace/RTOS/project_watch/App" -I../Middlewares/Third_Party/FreeRTOS/Source/CMSIS_RTOS_V2 -I"E:/UT/Emb/workspace/RTOS/project_watch/Core" -I"E:/UT/Emb/workspace/RTOS/project_watch/Drivers/SSD1306" -I"E:/UT/Emb/workspace/RTOS/project_watch/Debug/App" -O0 -ffunction-sections -fdata-sections -Wall -fstack-usage -fcyclomatic-complexity -MMD -MP -MF"$(@:%.o=%.d)" -MT"$@" --specs=nano.specs -mfpu=fpv4-sp-d16 -mfloat-abi=hard -mthumb -o "$@"

clean: clean-Drivers-2f-SSD1306

clean-Drivers-2f-SSD1306:
	-$(RM) ./Drivers/SSD1306/ssd1306.cyclo ./Drivers/SSD1306/ssd1306.d ./Drivers/SSD1306/ssd1306.o ./Drivers/SSD1306/ssd1306.su ./Drivers/SSD1306/ssd1306_fonts.cyclo ./Drivers/SSD1306/ssd1306_fonts.d ./Drivers/SSD1306/ssd1306_fonts.o ./Drivers/SSD1306/ssd1306_fonts.su

.PHONY: clean-Drivers-2f-SSD1306

