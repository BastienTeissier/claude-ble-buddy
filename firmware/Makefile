PORT ?= /dev/cu.usbserial-110
PIO  := uv run pio
ESP  := uv run esptool.py --port $(PORT)

.PHONY: help build upload flash monitor run clean erase chip-id

help:
	@awk 'BEGIN{FS=":.*##"} /^[a-zA-Z_-]+:.*##/{printf "  %-10s %s\n",$$1,$$2}' $(MAKEFILE_LIST)

build: ## Compile firmware
	$(PIO) run

upload: ## Flash firmware to PORT
	$(PIO) run -t upload --upload-port $(PORT)

flash: upload ## Alias for upload

monitor: ## Open serial monitor
	$(PIO) device monitor --port $(PORT)

run: upload monitor ## Flash then monitor

clean: ## Remove build artifacts
	$(PIO) run -t clean

erase: ## Erase flash
	$(ESP) erase-flash

chip-id: ## Identify chip on PORT
	$(ESP) chip-id
