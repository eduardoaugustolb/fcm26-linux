UNITY_PROJECT ?= unity-project
UNITY_LOG ?= unity-build/import.log
AUDIT_JSON ?= .quality/unity-audit.json
CHECK_ARGS ?=

check-fast:
	python3 tools/check_changes.py $(CHECK_ARGS)
	python3 -m unittest discover -s tools -p 'test_*.py'

check:
	python3 tools/check_changes.py $(CHECK_ARGS)
	python3 -m unittest discover -s tools -p 'test_*.py' -v

audit:
	python3 tools/unity_audit.py "$(UNITY_PROJECT)" --json-out "$(AUDIT_JSON)"

fix-scene-cycles:
	python3 tools/fix_scene_ref_cycles.py "$(UNITY_PROJECT)" --apply

verify-scene-cycles:
	python3 tools/fix_scene_ref_cycles.py "$(UNITY_PROJECT)" --verify

verify-import-log:
	python3 tools/unity_log_check.py "$(UNITY_LOG)"

clean:
	rm -rf .quality

SMOKE_PLAYER ?=
SMOKE_OUT ?= .quality/smoke

smoke:
	@test -n "$(SMOKE_PLAYER)" || { echo "uso: make smoke SMOKE_PLAYER=<player>" >&2; exit 1; }
	bash tools/smoke.sh "$(SMOKE_PLAYER)" "$(SMOKE_OUT)"

# Release smoke (#9): boot -> hub da carreira -> Match Day ao vivo -> save -> reload.
smoke-release:
	@test -n "$(SMOKE_PLAYER)" || { echo "uso: make smoke-release SMOKE_PLAYER=<player>" >&2; exit 1; }
	bash tools/smoke_release.sh "$(SMOKE_PLAYER)" "$(SMOKE_OUT)"

.PHONY: check-fast check audit clean fix-scene-cycles verify-scene-cycles verify-import-log smoke smoke-release
