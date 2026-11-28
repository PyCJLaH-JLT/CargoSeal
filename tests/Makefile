CC ?= cc
CFLAGS = -std=c11 -Wall -Wextra -Werror -g
BUILD = build/$(shell uname -s)-$(shell uname -m)
.PHONY: test clean
test: $(BUILD)/integer_format $(BUILD)/sensors $(BUILD)/light $(BUILD)/policy $(BUILD)/commands $(BUILD)/acceptance $(BUILD)/runtime $(BUILD)/custody $(BUILD)/diagnostics $(BUILD)/uart_observed
	./$(BUILD)/integer_format
	./$(BUILD)/sensors
	./$(BUILD)/light
	./$(BUILD)/policy
	./$(BUILD)/commands
	./$(BUILD)/acceptance
	./$(BUILD)/runtime
	./$(BUILD)/custody
	./$(BUILD)/diagnostics
	./$(BUILD)/uart_observed

$(BUILD)/uart_observed: test_uart_observed.c test_runtime.c fakes/main.h fakes/imu_bus.c fakes/lab3_board.c ../firmware/lab3-observed/Board/runtime.c ../firmware/Board/diagnostics.c ../firmware/Policy/custody_log.c ../firmware/Policy/container.c ../firmware/Policy/commands.c ../firmware/Sensors/mpu6050.c ../firmware/Sensors/light.c
	mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -DCS_HOST_TEST -Ifakes $(filter %.c,$(filter-out test_runtime.c,$^)) -lm -o $@
$(BUILD)/custody: test_custody.c ../firmware/Policy/custody_log.c
	mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $^ -o $@
$(BUILD)/diagnostics: test_diagnostics.c ../firmware/Board/diagnostics.c
	mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -DCS_HOST_TEST $^ -o $@
$(BUILD)/runtime: test_runtime.c fakes/imu_bus.c fakes/lab3_board.c ../firmware/Board/runtime.c ../firmware/Board/diagnostics.c ../firmware/Policy/custody_log.c ../firmware/Policy/container.c ../firmware/Policy/commands.c ../firmware/Sensors/mpu6050.c ../firmware/Sensors/light.c
	mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -DCS_HOST_TEST -Ifakes $^ -lm -o $@
$(BUILD)/acceptance: test_acceptance.c ../firmware/Policy/container.c
	mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $^ -lm -o $@
$(BUILD)/commands: test_commands.c ../firmware/Policy/container.c ../firmware/Policy/commands.c
	mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $^ -lm -o $@
$(BUILD)/policy: test_policy.c ../firmware/Policy/container.c
	mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $^ -lm -o $@
$(BUILD)/light: test_light.c ../firmware/Sensors/light.c
	mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $^ -lm -o $@
$(BUILD)/sensors: test_sensors.c ../firmware/Sensors/mpu6050.c
	mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $^ -lm -o $@
clean:
	rm -rf build


$(BUILD)/integer_format: test_integer_format.c ../firmware/Board/integer_format.c
	mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $^ -o $@
