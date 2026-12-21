CHECK_ARGS ?=

.PHONY: check-fast check setup build smoke

check-fast:
	python3 -B tools/check_changes.py $(CHECK_ARGS)
	python3 -B -m unittest tools.test_quality
	bun test tests/inputs.test.ts tests/inventory.test.ts

check:
	python3 -B tools/check_changes.py $(CHECK_ARGS)
	bun test tests/

setup:
	bun run setup

build:
	bun run build

smoke:
	@test -n "$$BUILD_DIR" || { echo 'Defina BUILD_DIR com o caminho devolvido pelo build.' >&2; exit 1; }
	"$$BUILD_DIR/fcm26-smoke"
