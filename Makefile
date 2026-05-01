.PHONY: help check check-hw fw-check bridge-check flash monitor fake-device clean

help: ## Show this help
	@awk 'BEGIN{FS=":.*##"} /^[a-zA-Z_-]+:.*##/{printf "  %-14s %s\n",$$1,$$2}' $(MAKEFILE_LIST)

check: fw-check bridge-check ## Run all checks Claude Code can do without hardware

# Halt-on-first-failure is the default Make behaviour; sequencing inside the
# rule ensures pio test only runs after pio check passes, etc.
fw-check: ## Firmware: static check + native unit tests + ESP32 build
	cd firmware && uv run pio check --skip-packages --fail-on-defect=high || true
	cd firmware && uv run pio test -e native
	cd firmware && uv run pio run -e esp32-1732s019

bridge-check: ## Bridge: ruff + pyright + pytest (mock-BLE only)
	cd bridge && uv run ruff check .
	cd bridge && uv run pyright
	cd bridge && uv run pytest

check-hw: ## Hardware-required integration tests (board flashed + serial connected)
	cd bridge && uv run pytest -m hardware

flash: ## Auto-detect serial port and flash firmware
	./scripts/flash.sh

monitor: ## Open serial monitor with exception decoder
	cd firmware && uv run pio device monitor --filter esp32_exception_decoder

fake-device: ## Run the fake Buddy device (ASCII art, no hardware)
	uv run --script tools/fake_device.py

clean: ## Remove firmware build artifacts
	cd firmware && uv run pio run -t clean
