include Makefile
# Replace only the product AO translation units. Keep the board and the port.
PROBE_OBJECTS = $(filter-out $(addprefix $(BUILD_DIR)/,bsp.o sensor.o console.o history.o measurements.o),$(OBJECTS))
probe: $(PROBE_OBJECTS) $(BUILD_DIR)/integration_probe.o
	$(CC) $^ $(filter-out -Wl$(comma)-Map%,$(LDFLAGS)) -Wl,-Map=$(BUILD_DIR)/integration-probe.map -o $(BUILD_DIR)/integration-probe.elf
	$(SZ) $(BUILD_DIR)/integration-probe.elf
$(BUILD_DIR)/integration_probe.o: ../tests/ao/integration_probe.c
	$(CC) -c $(CFLAGS) $< -o $@
comma := ,
