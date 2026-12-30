MODE ?= release
INET_ROOT ?= $(abspath ../inet)
OPTIONS = --deep --make-so -o ARDORA -O out -pARDORA -DINET_IMPORT -I. \
          -I"$(INET_ROOT)/src" -L"$(INET_ROOT)/src" '-lINET$$(D)' \
          -DINET_WITH_AIS -DINET_WITH_VDES \
          -DINET_WITH_SYNTHETICACOUSTICRANGINGEXCHANGE \
          -DINET_WITH_BUNDLETCPCLTLS -lssl -lcrypto

ifeq ($(shell grep -c '^\#define INET_WITH_VISUALIZATIONOSG' "$(INET_ROOT)/src/inet/features.h" 2>/dev/null),0)
OPTIONS += -X ardora/visualizer/osg
endif

.PHONY: all makefiles clean check
all: makefiles
	$(MAKE) -C src MODE=$(MODE)

makefiles:
	@test -f "$(INET_ROOT)/src/inet/features.h" || { echo "Set INET_ROOT to a built INET checkout"; exit 1; }
	cd src && opp_makemake -f $(OPTIONS)

clean:
	$(MAKE) -C src MODE=$(MODE) clean

check: all
	INET_ROOT="$(INET_ROOT)" python3 showcases/maritime/run_demo.py

.PHONY: check-services check-miot
check-services: all
	python3 tests/maritime/harbour_services.py --mode "$(MODE)"
	python3 showcases/maritimeltp/check.py --mode "$(MODE)"
	python3 showcases/dtncollection/check_withdrawal.py --mode "$(MODE)"
	python3 tests/maritime/acoustic_services.py --suite carp --mode "$(MODE)"
	python3 showcases/maritimeservices/check.py --mode "$(MODE)"
	python3 showcases/maritimeradio/check.py --mode "$(MODE)"
	uv run --with h5py python showcases/maritimecoast/check_hydro.py
	python3 -m unittest discover -s showcases/maritimecoast/field
	python3 showcases/maritimecoast/acoustic/test_profile.py

check-miot: all
	python3 tests/maritime/acoustic_services.py --suite miot --mode "$(MODE)"

.PHONY: docs preview-manual preview-theme publish-docs
docs:
	INET_ROOT="$(INET_ROOT)" uv run --python '>=3.13' --with-requirements doc/requirements.txt python doc/build.py

preview-manual:
	uv run --python '>=3.13' --with-requirements doc/requirements.txt python doc/build.py --preview

preview-theme:
	uv run --python '>=3.13' --with-requirements doc/requirements.txt python doc/build.py --theme

publish-docs:
	bash doc/publish.sh

.PHONY: check-archive
check-archive:
	python3 _scripts/check-reference-archive

.PHONY: check-feedback check-research check-feedback-reference check-placement check-observatory-xii check-observatory-xiii check-overlap
check-feedback:
	MODE=$(MODE) tests/run-test showcases/vdes/feedback/FeedbackPolicy.test showcases/vdes/feedback/Feedback.test

# These checks use the matched libraries already built for MODE.
check-research:
	@test -n "$(OUTPUT)" && test ! -e "$(OUTPUT)" || { echo "Set OUTPUT to a fresh directory"; exit 1; }
	MODE=$(MODE) tests/run-test showcases/vdes/feedback/FeedbackPolicy.test
	python3 showcases/contactstudy/native.py "$(OUTPUT)" --mode "$(MODE)"
	cmp "$(OUTPUT)/controls.json" audit/ocean/contactstudy/controls.json

check-observatory-xii:
	@test -n "$(OUTPUT)" && test ! -e "$(OUTPUT)" || { echo "Set OUTPUT to a fresh directory"; exit 1; }
	python3 showcases/observatoryxii/run.py "$(OUTPUT)" --mode "$(MODE)"
	cmp "$(OUTPUT)/packets.csv" audit/ocean/xii/packets.csv
	cmp "$(OUTPUT)/summary.csv" audit/ocean/xii/summary.csv

check-observatory-xiii:
	@test -n "$(OUTPUT)" && test ! -e "$(OUTPUT)" || { echo "Set OUTPUT to a fresh directory"; exit 1; }
	python3 showcases/observatoryxiii/run.py "$(OUTPUT)" --mode "$(MODE)"
	@set -e; for table in packets summary resilience; do \
	    cmp "$(OUTPUT)/$$table.csv" "audit/ocean/xiii/$$table.csv"; \
	done

.PHONY: check-passes check-observatory-xiv check-fleet-load
check-passes:
	@test -n "$(OUTPUT)"
	python3 showcases/vdes/feedback/passes.py "$(OUTPUT)" --mode "$(MODE)"
	python3 showcases/vdes/feedback/pass_analysis.py "$(OUTPUT)/trace.events" "$(OUTPUT)"
	@set -e; for table in geometry passes heldout; do \
	    cmp "$(OUTPUT)/$$table.csv" "audit/coexistence/passes/$$table.csv"; \
	done

check-observatory-xiv:
	@test -n "$(OUTPUT)"
	python3 showcases/observatoryxiv/run.py "$(OUTPUT)" --mode "$(MODE)"
	@set -e; for table in packets summary choices pairs resilience; do \
	    cmp "$(OUTPUT)/$$table.csv" "audit/ocean/xiv/$$table.csv"; \
	done

check-fleet-load:
	@test -n "$(OUTPUT)"
	python3 tests/maritime/fleet_load.py "$(OUTPUT)" --mode "$(MODE)" $(if $(BASELINE),--baseline "$(BASELINE)")

check-overlap:
	@test -n "$(OUTPUT)" && test ! -e "$(OUTPUT)" || { echo "Set OUTPUT to a fresh directory"; exit 1; }
	mkdir -p "$(OUTPUT)"
	MODE=$(MODE) OVERLAP_LOG="$$(realpath -- "$(OUTPUT)")/native.log" tests/run-test showcases/vdes/feedback/Overlap.test
	grep '^Feedback ' "$(OUTPUT)/native.log" > "$(OUTPUT)/trace.events"
	python3 showcases/vdes/feedback/overlap.py "$(OUTPUT)/trace.events" "$(OUTPUT)"
	@set -e; for table in passes holdout selected; do \
	    cmp "$(OUTPUT)/$$table.csv" "audit/coexistence/overlap/$$table.csv"; \
	done

check-feedback-reference:
	@test -n "$(OUTPUT)" && test ! -e "$(OUTPUT)" || { echo "Set OUTPUT to a fresh directory"; exit 1; }
	MODE=$(MODE) ARDORA_FEEDBACK_OUTPUT="$$(realpath -m -- "$(OUTPUT)")" tests/run-test showcases/vdes/feedback/Feedback.test
	python3 showcases/vdes/feedback/analyze.py "$(OUTPUT)/trace.events" > "$(OUTPUT)/replay.json"
	cmp "$(OUTPUT)/summary.json" "$(OUTPUT)/replay.json"
	cmp "$(OUTPUT)/trials.csv" audit/coexistence/uncertainty/trials.csv
	cmp "$(OUTPUT)/frontier.csv" audit/coexistence/uncertainty/frontier.csv

# Reuse the full-power baseline from check-feedback-reference.
check-placement:
	@test -f "$(OUTPUT)/trace.events" || { echo "Run check-feedback-reference with this OUTPUT first"; exit 1; }
	@set -e; for arm in half far half_far threshold; do \
	    python3 showcases/vdes/feedback/placement.py "$$arm" "$(OUTPUT)/$$arm" --mode "$(MODE)"; \
	done
	python3 showcases/vdes/feedback/compare_placement.py "$(OUTPUT)/trace.events" "$(OUTPUT)"
	python3 showcases/vdes/feedback/footprint.py "$(OUTPUT)/trace.events" "$(OUTPUT)/footprint.csv"
	@set -e; for table in passes choices summary footprint; do \
	    cmp "$(OUTPUT)/$$table.csv" "audit/coexistence/placement/$$table.csv"; \
	done

.PHONY: check-project check-models check-manual check-standards check-showcases benchmark-scripts
check-standards: check-project
	python3 doc/project/enforcement/check_inventory.py

check-project:
	# Catch shadowed tests, always-true tuple assertions and self-comparisons.
	uv run --with ruff==0.14.10 ruff check --isolated --select F811,F631,PLR0124 tests examples showcases doc/project
	uv run --with 'markdown-it-py>=3,<5' python doc/project/enforcement/check_project.py
	uv run --with 'markdown-it-py>=3,<5' python -m unittest discover -s doc/project/enforcement
	python3 doc/project/enforcement/fixtures.py
	python3 audit/phase-b/check.py
	python3 -m unittest discover -s tests/validation
	python3 -m unittest discover -s tests/maritime -p test_native_runner.py
	python3 -m unittest discover -s tests/maritime -p test_paired_campaign.py

check-models:
	python3 doc/project/enforcement/models.py "$(INET_ROOT)"

check-manual:
	uv run --python '>=3.13' --with-requirements doc/requirements.txt python doc/build.py --check

# Keep the numerical checks on the same NumPy as the recorded maritime studies.
SHOWCASE_PYTHON = uv run --python 3.14 --with numpy==2.5.5 python

check-showcases:
	python3 -S audit/reference/replay.py
	python3 -m unittest discover -s audit/ocean/calibration
	$(SHOWCASE_PYTHON) -m unittest discover -s audit/ocean/heldout
	$(SHOWCASE_PYTHON) -m unittest discover -s audit/ocean/deployment
	python3 -m unittest discover -s showcases/observatoryix
	python3 -m unittest discover -s showcases/observatoryx
	python3 -m unittest discover -s showcases/observatoryxi
	python3 -m unittest discover -s showcases/observatoryxii
	python3 -m unittest discover -s showcases/observatoryxiii
	python3 -m unittest discover -s showcases/observatoryxiv
	python3 -m unittest discover -s showcases/warningreplay
	python3 showcases/warningreplay/replay.py --check
	python3 -m unittest discover -s tests/maritime -p test_fleet_load.py
	python3 -m unittest discover -s showcases/acousticsensitivity
	python3 -m unittest discover -s showcases/contactstudy
	python3 -m unittest discover -s showcases/vdes/feedback
	python3 -m unittest discover -s examples/vdes -p test_offloading.py
	python3 showcases/nightwatch/replay.py --offline --check
	$(SHOWCASE_PYTHON) -m unittest discover -s showcases/ais/analysis
	$(SHOWCASE_PYTHON) -m unittest discover -s showcases/maritimecooperation
	$(SHOWCASE_PYTHON) -m unittest discover -s showcases/underwaterranging
	$(SHOWCASE_PYTHON) -m unittest discover -s showcases/vdes/constellation -p test_network_study.py
	$(SHOWCASE_PYTHON) -m unittest discover -s tests/maritime -p test_benchmark_scripts.py
	$(SHOWCASE_PYTHON) -m unittest discover -s tests/maritime -p test_ais_cadence.py

benchmark-scripts:
	$(SHOWCASE_PYTHON) tests/maritime/benchmark_scripts.py $(if $(OUTPUT),--output "$(OUTPUT)") $(if $(BASELINE),--baseline "$(BASELINE)")

.PHONY: validation
validation:
	INET_ROOT="$(INET_ROOT)" python3 tests/validation/validate.py --mode "$(MODE)" $(if $(JOBS),--jobs "$(JOBS)") $(if $(OUTPUT),--output "$(OUTPUT)")
