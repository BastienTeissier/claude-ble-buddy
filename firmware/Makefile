PORT ?= $(shell ls /dev/cu.usbserial-* /dev/cu.wchusbserial-* 2>/dev/null | head -n 1)
PIO  := uv run pio
ESP  := uv run esptool.py --port $(PORT)

.PHONY: help build upload flash monitor run clean erase chip-id port require-port

help:
	@awk 'BEGIN{FS=":.*##"} /^[a-zA-Z_-]+:.*##/{printf "  %-12s %s\n",$$1,$$2}' $(MAKEFILE_LIST)

require-port:
	@test -n "$(PORT)" || { echo "no /dev/cu.usbserial-* or /dev/cu.wchusbserial-* found; replug the board or pass PORT=..."; exit 1; }

port: ## Show resolved USB serial port
	@echo "PORT = $(PORT)"

build: ## Compile firmware
	$(PIO) run

upload: require-port ## Flash firmware to PORT
	$(PIO) run -t upload --upload-port $(PORT)

flash: upload ## Alias for upload

monitor: require-port ## Open serial monitor
	$(PIO) device monitor --port $(PORT)

run: upload monitor ## Flash then monitor

clean: ## Remove build artifacts
	$(PIO) run -t clean

erase: require-port ## Erase flash
	$(ESP) erase-flash

chip-id: require-port ## Identify chip on PORT
	$(ESP) chip-id
