UNITY_PROJECT ?= unity-project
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

clean:
	rm -rf .quality

.PHONY: check-fast check audit clean
