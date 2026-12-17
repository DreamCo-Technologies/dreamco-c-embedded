BUILD_DIR ?= build
CMAKE ?= cmake
CLANG ?= clang
CLANG_FORMAT ?= clang-format
CLANG_TIDY ?= clang-tidy
.PHONY: build test lint re clean

build:
	$(CMAKE) -S . -B $(BUILD_DIR) -DCMAKE_BUILD_TYPE=Debug -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
	$(CMAKE) --build $(BUILD_DIR) --parallel

test: build
	ctest --test-dir $(BUILD_DIR) --output-on-failure

lint: build
	@command -v $(CLANG_FORMAT) >/dev/null || { echo "clang-format is required (install clang-format)." >&2; exit 1; }
	@changed_files="$$(git diff --name-only origin/main...HEAD -- '*.c' '*.h')"; \
	if [ -n "$$changed_files" ]; then printf '%s\\n' "$$changed_files" | xargs -r $(CLANG_FORMAT) --dry-run --Werror; else echo "No changed C source/header files; preserving the existing formatting baseline."; fi
	@command -v $(CLANG_TIDY) >/dev/null || { echo "clang-tidy is required (install clang-tidy)." >&2; exit 1; }
	$(CLANG_TIDY) -p $(BUILD_DIR) src/*.c

re: build
	@mkdir -p $(BUILD_DIR)/re
	@: > $(BUILD_DIR)/re/disassembly.asm
	@: > $(BUILD_DIR)/re/symbols.txt
	@for binary in $(BUILD_DIR)/test_safety $(BUILD_DIR)/test_ring_buffer $(BUILD_DIR)/test_training_strategy $(BUILD_DIR)/arena_vc_log_001; do \
		test -x "$$binary" || { echo "Expected build output missing: $$binary" >&2; exit 1; }; \
		echo "===== $$binary =====" >> $(BUILD_DIR)/re/disassembly.asm; \
		objdump -d -M intel "$$binary" >> $(BUILD_DIR)/re/disassembly.asm; \
		echo "===== $$binary =====" >> $(BUILD_DIR)/re/symbols.txt; \
		nm -C "$$binary" >> $(BUILD_DIR)/re/symbols.txt; \
	done
	@for source in src/*.c; do \
		$(CLANG) -std=c11 -Iinclude $$(pkg-config --cflags json-c) -Xclang -ast-dump -fsyntax-only "$$source" > "$(BUILD_DIR)/re/$$(basename "$$source").ast.txt"; \
	done
	@test -s $(BUILD_DIR)/re/disassembly.asm -a -s $(BUILD_DIR)/re/symbols.txt || { echo "C disassembly or symbol artifacts are missing or empty." >&2; exit 1; }
	@echo "Reverse-engineering artifacts written to $(BUILD_DIR)/re/"

clean:
	rm -rf $(BUILD_DIR)
