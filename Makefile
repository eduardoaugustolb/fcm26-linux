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

SMOKE_PLAYER ?= unity-build/rebuild-he5TX3/linux-boot5/FCM26.x86_64
smoke:
	bash tools/smoke.sh "$(SMOKE_PLAYER)" .quality/smoke

clean:
	rm -rf .quality

.PHONY: check-fast check audit clean fix-scene-cycles verify-scene-cycles verify-import-log smoke
